#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

#include "log.h"
#include "imagedefines.h"
#include "imageheif.h"

#ifdef HAS_LIBHEIF
#ifdef HAS_LIBHEIF_BUNDLED
#include <api/libheif/heif.h>
#else
#include <libheif/heif.h>
#endif

namespace
{

thread_local std::string g_hdrLastError;

const char* kHdrChromaFull = "444";
const char* kHdrChromaSubsampled = "420";

void SetError(const std::string& error)
{
    g_hdrLastError = error;
    LOGE("HeifWriteHdrAvif: %s", error.c_str());
}

HeifHdrWriteOptions DefaultOptions()
{
    HeifHdrWriteOptions options{};
    options.struct_size = static_cast<int>(sizeof(HeifHdrWriteOptions));
    options.quality = 90;
    options.speed = 6;
    options.threads = 0;
    options.full_chroma = 1;
    options.peak_nits = 1000.0;
    options.min_nits = 0.005;
    return options;
}

bool NormalizeOptions(const HeifHdrWriteOptions* input,
                      HeifHdrWriteOptions& output, std::string& error)
{
    if (input == nullptr) {
        output = DefaultOptions();
        return true;
    }
    if (input->struct_size != 0 &&
        input->struct_size < static_cast<int>(sizeof(HeifHdrWriteOptions))) {
        error = "unsupported HDR write options struct size";
        return false;
    }

    output = *input;
    output.struct_size = static_cast<int>(sizeof(HeifHdrWriteOptions));
    if (output.quality < 0 || output.quality > 100) {
        error = "quality must be in 0..100";
        return false;
    }
    if (output.speed < 0 || output.speed > 9) {
        error = "speed must be in 0..9";
        return false;
    }
    if (output.threads < 0) {
        error = "threads must be >= 0";
        return false;
    }
    if (output.full_chroma != 0 && output.full_chroma != 1) {
        error = "full_chroma must be 0 or 1";
        return false;
    }
    if (!std::isfinite(output.peak_nits) || output.peak_nits <= 0.0 ||
        output.peak_nits > 10000.0) {
        error = "peak_nits must be in (0, 10000]";
        return false;
    }
    if (!std::isfinite(output.min_nits) || output.min_nits <= 0.0 ||
        output.min_nits > output.peak_nits) {
        error = "min_nits must be in (0, peak_nits]";
        return false;
    }
    return true;
}

bool EndsWithAvif(const char* filename)
{
    const std::string path(filename);
    if (path.size() < 5) {
        return false;
    }
    std::string extension = path.substr(path.size() - 5);
    for (char& c : extension) {
        c = static_cast<char>(
            std::tolower(static_cast<unsigned char>(c)));
    }
    return extension == ".avif";
}

double PqCodeToNits(uint16_t code)
{
    if (code == 0) {
        return 0.0;
    }

    const double m1 = 2610.0 / 16384.0;
    const double m2 = 2523.0 / 32.0;
    const double c1 = 3424.0 / 4096.0;
    const double c2 = 2413.0 / 128.0;
    const double c3 = 2392.0 / 128.0;

    const double n = static_cast<double>(code) / 1023.0;
    const double p = std::pow(n, 1.0 / m2);
    const double numerator = std::max(p - c1, 0.0);
    const double denominator = c2 - c3 * p;
    if (denominator <= 0.0) {
        return 10000.0;
    }
    return 10000.0 * std::pow(numerator / denominator, 1.0 / m1);
}

uint16_t LightLevelToU16(double value)
{
    const double rounded = std::round(value);
    const double clamped = std::min(65535.0, std::max(0.0, rounded));
    return static_cast<uint16_t>(clamped);
}

void ComputeLightLevels(const unsigned char* rgb10, int width, int height,
                        uint16_t& maxCll, uint16_t& maxFall)
{
    const size_t pixels =
        static_cast<size_t>(width) * static_cast<size_t>(height);
    double maximum = 0.0;
    double luminanceSum = 0.0;

    for (size_t i = 0; i < pixels; ++i) {
        const size_t offset = i * 6;
        const uint16_t r = static_cast<uint16_t>(
            rgb10[offset] | (rgb10[offset + 1] << 8));
        const uint16_t g = static_cast<uint16_t>(
            rgb10[offset + 2] | (rgb10[offset + 3] << 8));
        const uint16_t b = static_cast<uint16_t>(
            rgb10[offset + 4] | (rgb10[offset + 5] << 8));

        const double rNits = PqCodeToNits(std::min<uint16_t>(r, 1023));
        const double gNits = PqCodeToNits(std::min<uint16_t>(g, 1023));
        const double bNits = PqCodeToNits(std::min<uint16_t>(b, 1023));

        maximum = std::max(maximum, std::max(rNits, std::max(gNits, bNits)));
        luminanceSum += 0.2627 * rNits + 0.6780 * gNits + 0.0593 * bNits;
    }

    maxCll = LightLevelToU16(maximum);
    maxFall = LightLevelToU16(luminanceSum / static_cast<double>(pixels));
}

void FillMasteringDisplay(const HeifHdrWriteOptions& options,
                          heif_mastering_display_colour_volume& mdcv)
{
    std::memset(&mdcv, 0, sizeof(mdcv));

    mdcv.display_primaries_x[0] = 8500;   // green
    mdcv.display_primaries_y[0] = 39850;
    mdcv.display_primaries_x[1] = 6550;   // blue
    mdcv.display_primaries_y[1] = 2300;
    mdcv.display_primaries_x[2] = 35400;  // red
    mdcv.display_primaries_y[2] = 14600;
    mdcv.white_point_x = 15635;           // D65
    mdcv.white_point_y = 16450;

    const double maxRaw = std::round(options.peak_nits * 10000.0);
    const double minRaw = std::round(options.min_nits * 10000.0);
    uint32_t maxValue = static_cast<uint32_t>(
        std::min(100000000.0, std::max(50000.0, maxRaw)));
    uint32_t minValue = static_cast<uint32_t>(
        std::min(50000.0, std::max(1.0, minRaw)));
    if (minValue >= maxValue) {
        minValue = maxValue > 1 ? maxValue - 1 : 1;
    }

    mdcv.max_display_mastering_luminance = maxValue;
    mdcv.min_display_mastering_luminance = minValue;
}

bool SetEncoderInteger(heif_encoder* encoder, const char* name, int value,
                       std::string& error)
{
    const heif_error result =
        heif_encoder_set_parameter_integer(encoder, name, value);
    if (result.code != heif_error_Ok) {
        error = std::string("failed to set encoder parameter '") + name +
                "': " + (result.message == nullptr ? "" : result.message);
        return false;
    }
    return true;
}

int EncodeHdrAvif(const char* filename, int width, int height,
                  const unsigned char* rgb10,
                  const HeifHdrWriteOptions& options,
                  const char* chroma, std::string& error)
{
    heif_context* ctx = heif_context_alloc();
    if (ctx == nullptr) {
        error = "failed to allocate HEIF context";
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    heif_image* image = nullptr;
    heif_error result = heif_image_create(
        width, height, heif_colorspace_RGB,
        heif_chroma_interleaved_RRGGBB_LE, &image);
    if (result.code != heif_error_Ok || image == nullptr) {
        error = std::string("failed to create HDR image: ") +
                (result.message == nullptr ? "" : result.message);
        heif_context_free(ctx);
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    result = heif_image_add_plane(image, heif_channel_interleaved,
                                  width, height, 10);
    if (result.code != heif_error_Ok) {
        error = std::string("failed to add HDR image plane: ") +
                (result.message == nullptr ? "" : result.message);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    int stride = 0;
    uint8_t* plane = heif_image_get_plane(
        image, heif_channel_interleaved, &stride);
    if (plane == nullptr || stride <= 0) {
        error = "failed to access HDR image plane";
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_INTERNAL;
    }

    const size_t rowBytes = static_cast<size_t>(width) * 6;
    for (int y = 0; y < height; ++y) {
        std::memcpy(plane + static_cast<size_t>(y) * stride,
                    rgb10 + static_cast<size_t>(y) * rowBytes,
                    rowBytes);
    }

    heif_color_profile_nclx nclx{};
    nclx.version = 1;
    nclx.color_primaries = heif_color_primaries_ITU_R_BT_2020_2_and_2100_0;
    nclx.transfer_characteristics =
        heif_transfer_characteristic_ITU_R_BT_2100_0_PQ;
    nclx.matrix_coefficients =
        heif_matrix_coefficients_ITU_R_BT_2020_2_non_constant_luminance;
    nclx.full_range_flag = 1;

    result = heif_image_set_nclx_color_profile(image, &nclx);
    if (result.code != heif_error_Ok) {
        error = std::string("failed to set NCLX profile: ") +
                (result.message == nullptr ? "" : result.message);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_INTERNAL;
    }

    heif_content_light_level cll{};
    ComputeLightLevels(rgb10, width, height,
                       cll.max_content_light_level,
                       cll.max_pic_average_light_level);
    heif_image_set_content_light_level(image, &cll);

    heif_mastering_display_colour_volume mdcv{};
    FillMasteringDisplay(options, mdcv);
    heif_image_set_mastering_display_colour_volume(image, &mdcv);

    heif_encoder* encoder = nullptr;
    result = heif_context_get_encoder_for_format(
        ctx, heif_compression_AV1, &encoder);
    if (result.code != heif_error_Ok || encoder == nullptr) {
        error = "no AV1 encoder available";
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    result = heif_encoder_set_lossy_quality(encoder, options.quality);
    if (result.code != heif_error_Ok) {
        error = std::string("failed to set encoder quality: ") +
                (result.message == nullptr ? "" : result.message);
        heif_encoder_release(encoder);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    if (!SetEncoderInteger(encoder, "speed", options.speed, error)) {
        heif_encoder_release(encoder);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_CONVERSION_FAILED;
    }
    if (options.threads > 0 &&
        !SetEncoderInteger(encoder, "threads", options.threads, error)) {
        heif_encoder_release(encoder);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    result = heif_encoder_set_parameter_string(encoder, "chroma", chroma);
    if (result.code != heif_error_Ok) {
        error = std::string("failed to set encoder chroma: ") +
                (result.message == nullptr ? "" : result.message);
        heif_encoder_release(encoder);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    heif_encoding_options* encodingOptions = heif_encoding_options_alloc();
    if (encodingOptions == nullptr) {
        error = "failed to allocate HEIF encoding options";
        heif_encoder_release(encoder);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }
    encodingOptions->output_nclx_profile = &nclx;

    result = heif_context_encode_image(
        ctx, image, encoder, encodingOptions, nullptr);
    heif_encoding_options_free(encodingOptions);

    if (result.code != heif_error_Ok) {
        error = std::string("AVIF encode failed: ") +
                (result.message == nullptr ? "" : result.message);
        heif_encoder_release(encoder);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    result = heif_context_write_to_file(ctx, filename);
    heif_encoder_release(encoder);
    heif_image_release(image);
    heif_context_free(ctx);

    if (result.code != heif_error_Ok) {
        error = std::string("failed to write AVIF file: ") +
                (result.message == nullptr ? "" : result.message);
        return IMAGE_ERROR_FILE_WRITE_FAILED;
    }
    return IMAGE_ERROR_OK;
}

} // namespace

bool HeifHdrWriteSupported(void)
{
    heif_context* ctx = heif_context_alloc();
    if (ctx == nullptr) {
        SetError("failed to allocate HEIF context");
        return false;
    }

    heif_encoder* encoder = nullptr;
    const heif_error result = heif_context_get_encoder_for_format(
        ctx, heif_compression_AV1, &encoder);
    if (result.code != heif_error_Ok || encoder == nullptr) {
        SetError("no AV1 encoder available");
        heif_context_free(ctx);
        return false;
    }

    heif_encoder_release(encoder);
    heif_context_free(ctx);
    g_hdrLastError.clear();
    return true;
}

const char* HeifHdrLastError(void)
{
    return g_hdrLastError.c_str();
}

int HeifWriteHdrAvif(const char* filename, int width, int height,
                     const unsigned char* rgb10,
                     const HeifHdrWriteOptions* options)
{
    if (filename == nullptr || rgb10 == nullptr) {
        SetError("null parameter");
        return IMAGE_ERROR_NULL_POINTER;
    }
    if (width <= 0 || height <= 0) {
        SetError("invalid dimensions");
        return IMAGE_ERROR_INVALID_SIZE;
    }
    if (!EndsWithAvif(filename)) {
        SetError("output filename must end in .avif");
        return IMAGE_ERROR_INVALID_FORMAT;
    }

    HeifHdrWriteOptions normalized{};
    std::string error;
    if (!NormalizeOptions(options, normalized, error)) {
        SetError(error);
        return IMAGE_ERROR_INVALID_FORMAT;
    }
    if (normalized.full_chroma == 0 &&
        ((width % 2) != 0 || (height % 2) != 0)) {
        SetError("4:2:0 output requires even width and height");
        return IMAGE_ERROR_INVALID_SIZE;
    }

    const char* chroma = normalized.full_chroma != 0
                             ? kHdrChromaFull
                             : kHdrChromaSubsampled;
    int result = EncodeHdrAvif(filename, width, height, rgb10,
                               normalized, chroma, error);

    if (result == IMAGE_ERROR_CONVERSION_FAILED &&
        normalized.full_chroma != 0 &&
        ((width % 2) == 0 && (height % 2) == 0)) {
        error.clear();
        result = EncodeHdrAvif(filename, width, height, rgb10,
                               normalized, kHdrChromaSubsampled, error);
    }

    if (result != IMAGE_ERROR_OK) {
        if (error.empty()) {
            error = "HDR AVIF write failed";
        }
        SetError(error);
        return result;
    }

    g_hdrLastError.clear();
    return IMAGE_ERROR_OK;
}

#else  // !HAS_LIBHEIF

bool HeifHdrWriteSupported(void)
{
    return false;
}

const char* HeifHdrLastError(void)
{
    return "libheif not available";
}

int HeifWriteHdrAvif(const char*, int, int, const unsigned char*,
                     const HeifHdrWriteOptions*)
{
    LOGE("HeifWriteHdrAvif: libheif not available (rebuild with HAS_LIBHEIF)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

#endif  // HAS_LIBHEIF
