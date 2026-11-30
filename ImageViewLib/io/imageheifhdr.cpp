#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <vector>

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

const char* kChromaFull = "444";
const char* kChromaSubsampled = "420";

void SetError(const std::string& error)
{
    g_hdrLastError = error;
    LOGE("HeifWrite: %s", error.c_str());
}

// ---- HDR (PQ10) writer options --------------------------------------------

HeifHdrWriteOptions DefaultHdrOptions()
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

bool NormalizeHdrOptions(const HeifHdrWriteOptions* input,
                         HeifHdrWriteOptions& output, std::string& error)
{
    if (input == nullptr)
    {
        output = DefaultHdrOptions();
        return true;
    }
    if (input->struct_size != 0 &&
        input->struct_size < static_cast<int>(sizeof(HeifHdrWriteOptions)))
    {
        error = "unsupported HDR write options struct size";
        return false;
    }

    output = *input;
    output.struct_size = static_cast<int>(sizeof(HeifHdrWriteOptions));
    if (output.quality < 0 || output.quality > 100)
    {
        error = "quality must be in 0..100";
        return false;
    }
    if (output.speed < 0 || output.speed > 9)
    {
        error = "speed must be in 0..9";
        return false;
    }
    if (output.threads < 0)
    {
        error = "threads must be >= 0";
        return false;
    }
    if (output.full_chroma != 0 && output.full_chroma != 1)
    {
        error = "full_chroma must be 0 or 1";
        return false;
    }
    if (!std::isfinite(output.peak_nits) || output.peak_nits <= 0.0 ||
        output.peak_nits > 10000.0)
    {
        error = "peak_nits must be in (0, 10000]";
        return false;
    }
    if (!std::isfinite(output.min_nits) || output.min_nits <= 0.0 ||
        output.min_nits > output.peak_nits)
    {
        error = "min_nits must be in (0, peak_nits]";
        return false;
    }
    return true;
}

// ---- Generic 10/12-bit writer options -------------------------------------

HeifWrite16Options DefaultWrite16Options()
{
    HeifWrite16Options options{};
    options.struct_size = static_cast<int>(sizeof(HeifWrite16Options));
    options.quality = 90;
    options.speed = 6;
    options.threads = 0;
    options.full_chroma = 1;
    options.bit_depth = 10;
    options.channels = 3;
    options.transfer = heif_transfer_characteristic_ITU_R_BT_709_5;
    options.color_primaries = heif_color_primaries_ITU_R_BT_709_5;
    options.matrix_coefficients = heif_matrix_coefficients_ITU_R_BT_709_5;
    options.full_range = 1;
    options.peak_nits = 0.0f;
    options.min_nits = 0.005f;
    return options;
}

bool NormalizeWrite16Options(const HeifWrite16Options* input,
                             HeifWrite16Options& output, std::string& error)
{
    if (input == nullptr)
    {
        output = DefaultWrite16Options();
        return true;
    }
    if (input->struct_size != 0 &&
        input->struct_size < static_cast<int>(sizeof(HeifWrite16Options)))
    {
        error = "unsupported write options struct size";
        return false;
    }

    output = *input;
    output.struct_size = static_cast<int>(sizeof(HeifWrite16Options));
    if (output.quality < 0 || output.quality > 100)
    {
        error = "quality must be in 0..100";
        return false;
    }
    if (output.speed < 0 || output.speed > 9)
    {
        error = "speed must be in 0..9";
        return false;
    }
    if (output.threads < 0)
    {
        error = "threads must be >= 0";
        return false;
    }
    if (output.full_chroma != 0 && output.full_chroma != 1)
    {
        error = "full_chroma must be 0 or 1";
        return false;
    }
    if (output.full_range != 0 && output.full_range != 1)
    {
        error = "full_range must be 0 or 1";
        return false;
    }
    if (output.bit_depth != 10 && output.bit_depth != 12)
    {
        error = "bit_depth must be 10 or 12";
        return false;
    }
    if (output.channels != 3 && output.channels != 4)
    {
        error = "channels must be 3 or 4";
        return false;
    }

    const bool isPq =
        output.transfer == heif_transfer_characteristic_ITU_R_BT_2100_0_PQ;
    const bool isHlg =
        output.transfer == heif_transfer_characteristic_ITU_R_BT_2100_0_HLG;
    if (isPq || isHlg)
    {
        if (!std::isfinite(output.peak_nits) || output.peak_nits < 0.0f ||
            output.peak_nits > 10000.0f)
        {
            error = "peak_nits must be in [0, 10000]";
            return false;
        }
        if (output.peak_nits <= 0.0f)
            output.peak_nits = 1000.0f;   // derive is not possible without PQ scan
        if (!std::isfinite(output.min_nits) || output.min_nits <= 0.0f ||
            output.min_nits > output.peak_nits)
        {
            error = "min_nits must be in (0, peak_nits]";
            return false;
        }
    }
    return true;
}

bool EndsWithAvif(const char* filename)
{
    const std::string path(filename);
    if (path.size() < 5)
        return false;
    std::string extension = path.substr(path.size() - 5);
    for (char& c : extension)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return extension == ".avif";
}

// ---- HDR metadata helpers --------------------------------------------------

double PqCodeToNitsScaled(uint32_t code, uint32_t maxSample)
{
    if (code == 0 || maxSample == 0)
        return 0.0;

    const double m1 = 2610.0 / 16384.0;
    const double m2 = 2523.0 / 32.0;
    const double c1 = 3424.0 / 4096.0;
    const double c2 = 2413.0 / 128.0;
    const double c3 = 2392.0 / 128.0;

    const double n = static_cast<double>(code) / static_cast<double>(maxSample);
    const double p = std::pow(n, 1.0 / m2);
    const double numerator = std::max(p - c1, 0.0);
    const double denominator = c2 - c3 * p;
    if (denominator <= 0.0)
        return 10000.0;
    return 10000.0 * std::pow(numerator / denominator, 1.0 / m1);
}

uint16_t LightLevelToU16(double value)
{
    const double rounded = std::round(value);
    const double clamped = std::min(65535.0, std::max(0.0, rounded));
    return static_cast<uint16_t>(clamped);
}

// MaxCLL/MaxFALL from PQ samples. `channels` samples per pixel; only the first
// three (R,G,B) are used for luminance.
void ComputeLightLevels16(const uint16_t* samples, int width, int height,
                          int channels, int bits, uint16_t& maxCll,
                          uint16_t& maxFall)
{
    const uint32_t maxSample = (1u << bits) - 1u;
    const std::size_t pixels =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    double maximum = 0.0;
    double luminanceSum = 0.0;

    for (std::size_t i = 0; i < pixels; ++i)
    {
        const std::size_t o = i * static_cast<std::size_t>(channels);
        const uint32_t r = std::min<uint32_t>(samples[o + 0], maxSample);
        const uint32_t g = std::min<uint32_t>(samples[o + 1], maxSample);
        const uint32_t b = std::min<uint32_t>(samples[o + 2], maxSample);

        const double rNits = PqCodeToNitsScaled(r, maxSample);
        const double gNits = PqCodeToNitsScaled(g, maxSample);
        const double bNits = PqCodeToNitsScaled(b, maxSample);

        maximum = std::max(maximum, std::max(rNits, std::max(gNits, bNits)));
        luminanceSum += 0.2627 * rNits + 0.6780 * gNits + 0.0593 * bNits;
    }

    maxCll = LightLevelToU16(maximum);
    maxFall = LightLevelToU16(luminanceSum / static_cast<double>(pixels));
}

void FillMasteringDisplay(double peakNits, double minNits,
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

    const double maxRaw = std::round(peakNits * 10000.0);
    const double minRaw = std::round(minNits * 10000.0);
    uint32_t maxValue = static_cast<uint32_t>(
        std::min(100000000.0, std::max(50000.0, maxRaw)));
    uint32_t minValue = static_cast<uint32_t>(
        std::min(50000.0, std::max(1.0, minRaw)));
    if (minValue >= maxValue)
        minValue = maxValue > 1 ? maxValue - 1 : 1;

    mdcv.max_display_mastering_luminance = maxValue;
    mdcv.min_display_mastering_luminance = minValue;
}

bool SetEncoderInteger(heif_encoder* encoder, const char* name, int value,
                       std::string& error)
{
    const heif_error result =
        heif_encoder_set_parameter_integer(encoder, name, value);
    if (result.code != heif_error_Ok)
    {
        error = std::string("failed to set encoder parameter '") + name +
                "': " + (result.message == nullptr ? "" : result.message);
        return false;
    }
    return true;
}

struct Encode16Request
{
    const char* filename = nullptr;
    int width = 0;
    int height = 0;
    int channels = 0;
    int bitDepth = 10;
    const uint16_t* samples = nullptr;
    int quality = 90;
    int speed = 6;
    int threads = 0;
    const char* chroma = kChromaFull;
    heif_color_profile_nclx nclx{};
    bool writeHdrMetadata = false;
    bool isPq = false;
    float peakNits = 1000.0f;
    float minNits = 0.005f;
};

int EncodeAvif16(const Encode16Request& req, std::string& error)
{
    heif_context* ctx = heif_context_alloc();
    if (ctx == nullptr)
    {
        error = "failed to allocate HEIF context";
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    const heif_chroma chroma = (req.channels == 3)
        ? heif_chroma_interleaved_RRGGBB_LE
        : heif_chroma_interleaved_RRGGBBAA_LE;

    heif_image* image = nullptr;
    heif_error result = heif_image_create(
        req.width, req.height, heif_colorspace_RGB, chroma, &image);
    if (result.code != heif_error_Ok || image == nullptr)
    {
        error = std::string("failed to create image: ") +
                (result.message == nullptr ? "" : result.message);
        heif_context_free(ctx);
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    result = heif_image_add_plane(image, heif_channel_interleaved,
                                  req.width, req.height, req.bitDepth);
    if (result.code != heif_error_Ok)
    {
        error = std::string("failed to add image plane: ") +
                (result.message == nullptr ? "" : result.message);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    int stride = 0;
    uint8_t* plane = heif_image_get_plane(
        image, heif_channel_interleaved, &stride);
    const std::size_t rowBytes =
        static_cast<std::size_t>(req.width) *
        static_cast<std::size_t>(req.channels) * sizeof(uint16_t);
    if (plane == nullptr || stride <= 0 ||
        static_cast<std::size_t>(stride) < rowBytes)
    {
        error = "failed to access image plane";
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_INTERNAL;
    }

    const uint8_t* srcBytes =
        reinterpret_cast<const uint8_t*>(req.samples);
    for (int y = 0; y < req.height; ++y)
    {
        std::memcpy(plane + static_cast<std::size_t>(y) *
                        static_cast<std::size_t>(stride),
                    srcBytes + static_cast<std::size_t>(y) * rowBytes,
                    rowBytes);
    }

    heif_color_profile_nclx nclx = req.nclx;
    result = heif_image_set_nclx_color_profile(image, &nclx);
    if (result.code != heif_error_Ok)
    {
        error = std::string("failed to set NCLX profile: ") +
                (result.message == nullptr ? "" : result.message);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_INTERNAL;
    }

    if (req.writeHdrMetadata)
    {
        heif_content_light_level cll{};
        if (req.isPq)
        {
            ComputeLightLevels16(req.samples, req.width, req.height,
                                 req.channels, req.bitDepth,
                                 cll.max_content_light_level,
                                 cll.max_pic_average_light_level);
        }
        heif_image_set_content_light_level(image, &cll);

        heif_mastering_display_colour_volume mdcv{};
        FillMasteringDisplay(static_cast<double>(req.peakNits),
                             static_cast<double>(req.minNits), mdcv);
        heif_image_set_mastering_display_colour_volume(image, &mdcv);
    }

    heif_encoder* encoder = nullptr;
    result = heif_context_get_encoder_for_format(
        ctx, heif_compression_AV1, &encoder);
    if (result.code != heif_error_Ok || encoder == nullptr)
    {
        error = "no AV1 encoder available (only .avif 10/12-bit output is supported)";
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    result = heif_encoder_set_lossy_quality(encoder, req.quality);
    if (result.code != heif_error_Ok)
    {
        error = std::string("failed to set encoder quality: ") +
                (result.message == nullptr ? "" : result.message);
        heif_encoder_release(encoder);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    if (!SetEncoderInteger(encoder, "speed", req.speed, error) ||
        (req.threads > 0 &&
         !SetEncoderInteger(encoder, "threads", req.threads, error)))
    {
        heif_encoder_release(encoder);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    result = heif_encoder_set_parameter_string(encoder, "chroma", req.chroma);
    if (result.code != heif_error_Ok)
    {
        error = std::string("failed to set encoder chroma: ") +
                (result.message == nullptr ? "" : result.message);
        heif_encoder_release(encoder);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    heif_encoding_options* encodingOptions = heif_encoding_options_alloc();
    if (encodingOptions == nullptr)
    {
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

    if (result.code != heif_error_Ok)
    {
        error = std::string("AVIF encode failed: ") +
                (result.message == nullptr ? "" : result.message);
        heif_encoder_release(encoder);
        heif_image_release(image);
        heif_context_free(ctx);
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    result = heif_context_write_to_file(ctx, req.filename);
    heif_encoder_release(encoder);
    heif_image_release(image);
    heif_context_free(ctx);

    if (result.code != heif_error_Ok)
    {
        error = std::string("failed to write AVIF file: ") +
                (result.message == nullptr ? "" : result.message);
        return IMAGE_ERROR_FILE_WRITE_FAILED;
    }
    return IMAGE_ERROR_OK;
}

bool Av1Available()
{
    heif_context* ctx = heif_context_alloc();
    if (ctx == nullptr)
        return false;

    heif_encoder* encoder = nullptr;
    const heif_error result = heif_context_get_encoder_for_format(
        ctx, heif_compression_AV1, &encoder);
    const bool available = result.code == heif_error_Ok && encoder != nullptr;
    if (encoder != nullptr)
        heif_encoder_release(encoder);
    heif_context_free(ctx);
    return available;
}

} // namespace

bool HeifHdrWriteSupported(void)
{
    const bool available = Av1Available();
    if (!available)
        SetError("no AV1 encoder available");
    else
        g_hdrLastError.clear();
    return available;
}

const char* HeifHdrLastError(void)
{
    return g_hdrLastError.c_str();
}

bool HeifWrite16Supported(void)
{
    // Encoder availability does not change at runtime; cache it so per-frame
    // UI checks do not allocate a HEIF context every frame.
    static const bool available = Av1Available();
    if (!available && g_hdrLastError.empty())
        g_hdrLastError = "no AV1 encoder available";
    return available;
}

const char* HeifWrite16LastError(void)
{
    return g_hdrLastError.c_str();
}

int HeifWrite16(const char* filename, int width, int height,
                const uint16_t* samples, const HeifWrite16Options* options)
{
    if (filename == nullptr || samples == nullptr)
    {
        SetError("null parameter");
        return IMAGE_ERROR_NULL_POINTER;
    }
    if (width <= 0 || height <= 0)
    {
        SetError("invalid dimensions");
        return IMAGE_ERROR_INVALID_SIZE;
    }
    if (!EndsWithAvif(filename))
    {
        SetError("10/12-bit output is only supported for .avif files");
        return IMAGE_ERROR_INVALID_FORMAT;
    }

    HeifWrite16Options normalized{};
    std::string error;
    if (!NormalizeWrite16Options(options, normalized, error))
    {
        SetError(error);
        return IMAGE_ERROR_INVALID_FORMAT;
    }
    if (normalized.full_chroma == 0 &&
        ((width % 2) != 0 || (height % 2) != 0))
    {
        SetError("4:2:0 output requires even width and height");
        return IMAGE_ERROR_INVALID_SIZE;
    }

    Encode16Request req;
    req.filename = filename;
    req.width = width;
    req.height = height;
    req.channels = normalized.channels;
    req.bitDepth = normalized.bit_depth;
    req.samples = samples;
    req.quality = normalized.quality;
    req.speed = normalized.speed;
    req.threads = normalized.threads;

    req.nclx.version = 1;
    req.nclx.color_primaries =
        static_cast<heif_color_primaries>(normalized.color_primaries);
    req.nclx.transfer_characteristics =
        static_cast<heif_transfer_characteristics>(normalized.transfer);
    req.nclx.matrix_coefficients =
        static_cast<heif_matrix_coefficients>(normalized.matrix_coefficients);
    req.nclx.full_range_flag =
        static_cast<uint8_t>(normalized.full_range ? 1 : 0);

    req.isPq = normalized.transfer ==
        heif_transfer_characteristic_ITU_R_BT_2100_0_PQ;
    const bool isHlg = normalized.transfer ==
        heif_transfer_characteristic_ITU_R_BT_2100_0_HLG;
    req.writeHdrMetadata = req.isPq || isHlg;
    req.peakNits = normalized.peak_nits;
    req.minNits = normalized.min_nits;

    const char* chroma = normalized.full_chroma != 0
        ? kChromaFull : kChromaSubsampled;
    req.chroma = chroma;

    int result = EncodeAvif16(req, error);
    if (result == IMAGE_ERROR_CONVERSION_FAILED &&
        normalized.full_chroma != 0 &&
        (width % 2) == 0 && (height % 2) == 0)
    {
        error.clear();
        req.chroma = kChromaSubsampled;
        result = EncodeAvif16(req, error);
    }

    if (result != IMAGE_ERROR_OK)
    {
        if (error.empty())
            error = "AVIF write failed";
        SetError(error);
        return result;
    }

    g_hdrLastError.clear();
    return IMAGE_ERROR_OK;
}

int HeifWriteHdrAvif(const char* filename, int width, int height,
                     const unsigned char* rgb10,
                     const HeifHdrWriteOptions* options)
{
    if (filename == nullptr || rgb10 == nullptr)
    {
        SetError("null parameter");
        return IMAGE_ERROR_NULL_POINTER;
    }
    if (width <= 0 || height <= 0)
    {
        SetError("invalid dimensions");
        return IMAGE_ERROR_INVALID_SIZE;
    }
    if (!EndsWithAvif(filename))
    {
        SetError("output filename must end in .avif");
        return IMAGE_ERROR_INVALID_FORMAT;
    }

    HeifHdrWriteOptions normalized{};
    std::string error;
    if (!NormalizeHdrOptions(options, normalized, error))
    {
        SetError(error);
        return IMAGE_ERROR_INVALID_FORMAT;
    }
    if (normalized.full_chroma == 0 &&
        ((width % 2) != 0 || (height % 2) != 0))
    {
        SetError("4:2:0 output requires even width and height");
        return IMAGE_ERROR_INVALID_SIZE;
    }

    // The byte buffer may be unaligned for uint16_t access, so materialise an
    // aligned copy before handing it to the generic writer.
    const std::size_t sampleCount =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3;
    std::vector<uint16_t> samples;
    try
    {
        samples.resize(sampleCount);
    }
    catch (const std::bad_alloc&)
    {
        SetError("out of memory while copying HDR samples");
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }
    std::memcpy(samples.data(), rgb10, sampleCount * sizeof(uint16_t));

    HeifWrite16Options writeOptions{};
    writeOptions.struct_size = static_cast<int>(sizeof(HeifWrite16Options));
    writeOptions.quality = normalized.quality;
    writeOptions.speed = normalized.speed;
    writeOptions.threads = normalized.threads;
    writeOptions.full_chroma = normalized.full_chroma;
    writeOptions.bit_depth = 10;
    writeOptions.channels = 3;
    writeOptions.transfer = heif_transfer_characteristic_ITU_R_BT_2100_0_PQ;
    writeOptions.color_primaries =
        heif_color_primaries_ITU_R_BT_2020_2_and_2100_0;
    writeOptions.matrix_coefficients =
        heif_matrix_coefficients_ITU_R_BT_2020_2_non_constant_luminance;
    writeOptions.full_range = 1;
    writeOptions.peak_nits = static_cast<float>(normalized.peak_nits);
    writeOptions.min_nits = static_cast<float>(normalized.min_nits);

    return HeifWrite16(filename, width, height, samples.data(), &writeOptions);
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

bool HeifWrite16Supported(void)
{
    return false;
}

const char* HeifWrite16LastError(void)
{
    return "libheif not available";
}

int HeifWriteHdrAvif(const char*, int, int, const unsigned char*,
                     const HeifHdrWriteOptions*)
{
    LOGE("HeifWriteHdrAvif: libheif not available (rebuild with HAS_LIBHEIF)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

int HeifWrite16(const char*, int, int, const uint16_t*,
                const HeifWrite16Options*)
{
    LOGE("HeifWrite16: libheif not available (rebuild with HAS_LIBHEIF)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

#endif  // HAS_LIBHEIF
