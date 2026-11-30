#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <cstdint>
#include <string>
#include <memory>
#include <new>
#include <vector>
#include "log.h"
#include "imagedefines.h"
#include "imageheif.h"
#include "imagehdr.h"
#include "imagemetareader.h"

// ============================================================================
// HEIF / AVIF I/O 鈥?libheif wrapper (optional, guarded by HAS_LIBHEIF).
// ============================================================================

#ifdef HAS_LIBHEIF
// Support both system-installed and bundled libheif include paths
#ifdef HAS_LIBHEIF_BUNDLED
#include <api/libheif/heif.h>
#else
#include <libheif/heif.h>
#endif

int HeifRead(const char* filename, Image::ImageBuffer& out)
{
    out.Reset();
    if (!filename) {
        LOGE("HeifRead: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    // Create heif context and read file
    struct heif_context* ctx = heif_context_alloc();
    if (!ctx) {
        LOGE("HeifRead: failed to allocate context");
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    struct heif_error err = heif_context_read_from_file(ctx, filename, nullptr);
    if (err.code != heif_error_Ok) {
        LOGE("HeifRead: cannot open %s 鈥?%s", filename, err.message);
        heif_context_free(ctx);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }

    // Get primary image handle
    struct heif_image_handle* handle = nullptr;
    err = heif_context_get_primary_image_handle(ctx, &handle);
    if (err.code != heif_error_Ok) {
        LOGE("HeifRead: no primary image in %s", filename);
        heif_context_free(ctx);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    const int width  = heif_image_handle_get_width(handle);
    const int height = heif_image_handle_get_height(handle);

    if (width <= 0 || height <= 0) {
        LOGE("HeifRead: invalid dimensions %dx%d", width, height);
        heif_image_handle_release(handle);
        heif_context_free(ctx);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    // ---- Color profile / bit depth: HDR detection -------------------------
    const int lumaBits = heif_image_handle_get_luma_bits_per_pixel(handle);
    int transferCode = 0;
    bool bt2020Primaries = false;
    heif_color_profile_nclx* nclx = nullptr;
    if (heif_image_handle_get_nclx_color_profile(handle, &nclx).code == heif_error_Ok &&
        nclx != nullptr) {
        transferCode = static_cast<int>(nclx->transfer_characteristics);
        bt2020Primaries =
            (nclx->color_primaries == heif_color_primaries_ITU_R_BT_2020_2_and_2100_0);
        heif_nclx_color_profile_free(nclx);
    }

    ImageHdr::ToneMapOptions toneOptions = ImageHdr::ResolveToneMapOptions();
    const bool isHdrTransfer =
        transferCode == heif_transfer_characteristic_ITU_R_BT_2100_0_PQ ||
        transferCode == heif_transfer_characteristic_ITU_R_BT_2100_0_HLG;
    const bool useHdr = (lumaBits > 8) && isHdrTransfer && (toneOptions.enabled != 0);

    if (useHdr) {
        // Decode to 16-bit interleaved RGBA.  libheif keeps the source bit
        // depth (>= 10) because RRGGBBAA is a high-bit-depth chroma format.
        struct heif_image* hdrImg = nullptr;
        err = heif_decode_image(handle, &hdrImg, heif_colorspace_RGB,
                                heif_chroma_interleaved_RRGGBBAA_LE, nullptr);
        if (err.code != heif_error_Ok) {
            LOGE("HeifRead: HDR decode failed for %s - %s", filename, err.message);
            heif_image_handle_release(handle);
            heif_context_free(ctx);
            return IMAGE_ERROR_FILE_READ_FAILED;
        }

        int stride = 0;
        const uint8_t* plane = heif_image_get_plane_readonly(
            hdrImg, heif_channel_interleaved, &stride);
        int bits = heif_image_get_bits_per_pixel_range(
            hdrImg, heif_channel_interleaved);
        if (bits < 9 || bits > 16)
            bits = lumaBits;
        if (bits < 9 || bits > 16)
            bits = 10;

        if (!plane || stride < width * 4 * 2) {
            LOGE("HeifRead: invalid HDR plane for %s", filename);
            heif_image_release(hdrImg);
            heif_image_handle_release(handle);
            heif_context_free(ctx);
            return IMAGE_ERROR_FILE_READ_FAILED;
        }

        // Prefer CLL (MaxCLL) over the ST 2086 mastering peak when present.
        heif_content_light_level cll = {};
        heif_mastering_display_colour_volume mdcv = {};
        if (heif_image_handle_get_content_light_level(handle, &cll) &&
            cll.max_content_light_level > 0) {
            toneOptions.sourcePeakNits = static_cast<float>(cll.max_content_light_level);
        } else if (heif_image_handle_get_mastering_display_colour_volume(handle, &mdcv) &&
                   mdcv.max_display_mastering_luminance > 0) {
            toneOptions.sourcePeakNits =
                static_cast<float>(mdcv.max_display_mastering_luminance) / 10000.0f;
        }

        const ImageHdr::TransferFunction transfer =
            (transferCode == heif_transfer_characteristic_ITU_R_BT_2100_0_PQ)
                ? ImageHdr::TRANSFER_PQ : ImageHdr::TRANSFER_HLG;

        Image::ImageBuffer toneMapped = Image::ImageBuffer::Alloc(width, height, 4);
        int toneResult = IMAGE_ERROR_OUT_OF_MEMORY;
        if (toneMapped.Valid()) {
            toneResult = ImageHdr::ToneMapHdr2Sdr(
                reinterpret_cast<const uint16_t*>(plane), width, height, 4,
                stride, bits, bt2020Primaries, transfer, toneOptions,
                toneMapped.data, 4);
        }

        heif_image_release(hdrImg);
        heif_image_handle_release(handle);
        heif_context_free(ctx);

        if (toneResult != IMAGE_ERROR_OK) {
            LOGE("HeifRead: tone mapping failed for %s (code %d)",
                 filename, toneResult);
            return toneResult;
        }
        if (!toneMapped.Valid())
            return IMAGE_ERROR_INVALID_SIZE;

        LOGI("load HDR image: %s with %d x %d, %d-bit %s", filename, width,
             height, bits, transfer == ImageHdr::TRANSFER_PQ ? "PQ" : "HLG");
        out = std::move(toneMapped);
        return IMAGE_ERROR_OK;
    }

    // Decode to RGBA (interleaved)
    struct heif_image* heifImg = nullptr;
    err = heif_decode_image(handle, &heifImg, heif_colorspace_RGB,
                             heif_chroma_interleaved_RGBA, nullptr);
    if (err.code != heif_error_Ok) {
        LOGE("HeifRead: decode failed for %s 鈥?%s", filename, err.message);
        heif_image_handle_release(handle);
        heif_context_free(ctx);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    int stride = 0;
    const uint8_t* srcData = heif_image_get_plane_readonly(heifImg,
        heif_channel_interleaved, &stride);

    if (!srcData || stride < width * 4) {
        LOGE("HeifRead: invalid decoded plane");
        heif_image_release(heifImg);
        heif_image_handle_release(handle);
        heif_context_free(ctx);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    // Keep the heif_image alive through the caller's buffer.  This avoids a
    // full-frame copy even when libheif's stride differs from width * 4.
    std::shared_ptr<void> owner(heifImg, [](void* p) {
        heif_image_release(static_cast<struct heif_image*>(p));
    });
    Image::ImageBuffer buf = Image::ImageBuffer::Wrap(
        const_cast<uint8_t*>(srcData),
        static_cast<size_t>(stride) * static_cast<size_t>(height),
        width, height, 4, static_cast<size_t>(stride), std::move(owner));

    heif_image_handle_release(handle);
    heif_context_free(ctx);

    if (!buf.Valid())
        return IMAGE_ERROR_INVALID_SIZE;

    out = std::move(buf);
    return IMAGE_ERROR_OK;
}

int HeifRead16(const char* filename, HeifImage16& out, int preferredChannels)
{
    out = HeifImage16{};
    if (!filename)
        return IMAGE_ERROR_NULL_POINTER;

    int channels = (preferredChannels == 3) ? 3 : 4;

    struct heif_context* ctx = heif_context_alloc();
    if (!ctx)
        return IMAGE_ERROR_OUT_OF_MEMORY;

    struct heif_error err = heif_context_read_from_file(ctx, filename, nullptr);
    if (err.code != heif_error_Ok)
    {
        LOGE("HeifRead16: cannot open %s -- %s", filename, err.message);
        heif_context_free(ctx);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }

    struct heif_image_handle* handle = nullptr;
    err = heif_context_get_primary_image_handle(ctx, &handle);
    if (err.code != heif_error_Ok || handle == nullptr)
    {
        heif_context_free(ctx);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    const int width = heif_image_handle_get_width(handle);
    const int height = heif_image_handle_get_height(handle);
    if (width <= 0 || height <= 0)
    {
        heif_image_handle_release(handle);
        heif_context_free(ctx);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    const int lumaBits = heif_image_handle_get_luma_bits_per_pixel(handle);

    struct heif_image* image = nullptr;
    heif_chroma chroma = (channels == 3) ? heif_chroma_interleaved_RRGGBB_LE
                                         : heif_chroma_interleaved_RRGGBBAA_LE;
    err = heif_decode_image(handle, &image, heif_colorspace_RGB, chroma, nullptr);
    if ((err.code != heif_error_Ok || image == nullptr) && channels == 3)
    {
        // Some decoders only expose interleaved output with alpha; fall back to
        // RGBA rather than failing the whole read.
        if (image != nullptr)
            heif_image_release(image);
        image = nullptr;
        channels = 4;
        chroma = heif_chroma_interleaved_RRGGBBAA_LE;
        err = heif_decode_image(handle, &image, heif_colorspace_RGB, chroma, nullptr);
    }
    if (err.code != heif_error_Ok || image == nullptr)
    {
        LOGE("HeifRead16: decode failed for %s -- %s", filename, err.message);
        heif_image_handle_release(handle);
        heif_context_free(ctx);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    int stride = 0;
    const uint8_t* plane = heif_image_get_plane_readonly(
        image, heif_channel_interleaved, &stride);
    int bits = heif_image_get_bits_per_pixel_range(image, heif_channel_interleaved);
    if (bits < 8 || bits > 16)
        bits = lumaBits;
    if (bits < 8 || bits > 16)
        bits = 10;

    const std::size_t rowBytes =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(channels) *
        sizeof(uint16_t);
    if (plane == nullptr || stride <= 0 ||
        static_cast<std::size_t>(stride) < rowBytes)
    {
        LOGE("HeifRead16: invalid decoded plane for %s", filename);
        heif_image_release(image);
        heif_image_handle_release(handle);
        heif_context_free(ctx);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    // ---- Color description ------------------------------------------------
    int transferCode = 0;
    int colorPrimaries = 0;
    int matrixCoefficients = 0;
    bool fullRange = false;
    bool bt2020Primaries = false;
    heif_color_profile_nclx* nclx = nullptr;
    if (heif_image_handle_get_nclx_color_profile(handle, &nclx).code ==
            heif_error_Ok && nclx != nullptr)
    {
        transferCode = static_cast<int>(nclx->transfer_characteristics);
        colorPrimaries = static_cast<int>(nclx->color_primaries);
        matrixCoefficients = static_cast<int>(nclx->matrix_coefficients);
        fullRange = nclx->full_range_flag != 0;
        bt2020Primaries = nclx->color_primaries ==
            heif_color_primaries_ITU_R_BT_2020_2_and_2100_0;
        heif_nclx_color_profile_free(nclx);
    }

    float sourcePeakNits = 0.0f;
    unsigned maxCll = 0;
    unsigned maxFall = 0;
    double maxDml = 0.0;
    double minDml = 0.0;

    heif_content_light_level cll = {};
    if (heif_image_handle_get_content_light_level(handle, &cll))
    {
        maxCll = cll.max_content_light_level;
        maxFall = cll.max_pic_average_light_level;
        if (cll.max_content_light_level > 0)
            sourcePeakNits = static_cast<float>(cll.max_content_light_level);
    }

    heif_mastering_display_colour_volume mdcv = {};
    if (heif_image_handle_get_mastering_display_colour_volume(handle, &mdcv))
    {
        maxDml = static_cast<double>(mdcv.max_display_mastering_luminance);
        minDml = static_cast<double>(mdcv.min_display_mastering_luminance);
        if (sourcePeakNits == 0.0f && maxDml > 0.0)
            sourcePeakNits = static_cast<float>(maxDml / 10000.0);
    }

    const std::size_t sampleCount =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height) *
        static_cast<std::size_t>(channels);
    try
    {
        out.samples.resize(sampleCount);
    }
    catch (const std::bad_alloc&)
    {
        heif_image_release(image);
        heif_image_handle_release(handle);
        heif_context_free(ctx);
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    const std::size_t rowSamples =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(channels);
    for (int y = 0; y < height; ++y)
    {
        std::memcpy(out.samples.data() + static_cast<std::size_t>(y) * rowSamples,
                    plane + static_cast<std::size_t>(y) * static_cast<std::size_t>(stride),
                    rowBytes);
    }

    out.width = width;
    out.height = height;
    out.channels = channels;
    out.bitsPerChannel = bits;
    out.transferCode = transferCode;
    out.colorPrimaries = colorPrimaries;
    out.matrixCoefficients = matrixCoefficients;
    out.fullRange = fullRange;
    out.bt2020Primaries = bt2020Primaries;
    out.sourcePeakNits = sourcePeakNits;
    out.maxContentLightLevel = maxCll;
    out.maxPicAverageLightLevel = maxFall;
    out.maxDisplayMasteringLuminance = maxDml;
    out.minDisplayMasteringLuminance = minDml;

    heif_image_release(image);
    heif_image_handle_release(handle);
    heif_context_free(ctx);

    LOGI("load HEIF %d-bit image: %s (%dx%d, %d ch)", bits, filename, width,
         height, channels);
    return IMAGE_ERROR_OK;
}

int HeifProbeBitDepth(const char* filename)
{
    if (!filename)
        return 0;

    struct heif_context* ctx = heif_context_alloc();
    if (!ctx)
        return 0;

    struct heif_error err = heif_context_read_from_file(ctx, filename, nullptr);
    if (err.code != heif_error_Ok)
    {
        heif_context_free(ctx);
        return 0;
    }

    struct heif_image_handle* handle = nullptr;
    err = heif_context_get_primary_image_handle(ctx, &handle);
    if (err.code != heif_error_Ok || handle == nullptr)
    {
        heif_context_free(ctx);
        return 0;
    }

    const int bits = heif_image_handle_get_luma_bits_per_pixel(handle);
    heif_image_handle_release(handle);
    heif_context_free(ctx);
    return bits > 0 ? bits : 0;
}

int HeifReadMetadata(const char* filename, Image::ImageMetadata& out)
{
    if (!filename)
        return IMAGE_ERROR_NULL_POINTER;

    struct heif_context* ctx = heif_context_alloc();
    if (!ctx)
        return IMAGE_ERROR_OUT_OF_MEMORY;

    struct heif_error err = heif_context_read_from_file(ctx, filename, nullptr);
    if (err.code != heif_error_Ok)
    {
        LOGE("HeifReadMetadata: cannot open %s -- %s", filename, err.message);
        heif_context_free(ctx);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }

    struct heif_image_handle* handle = nullptr;
    err = heif_context_get_primary_image_handle(ctx, &handle);
    if (err.code != heif_error_Ok)
    {
        heif_context_free(ctx);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    int result = IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    const int count = heif_image_handle_get_number_of_metadata_blocks(handle, "Exif");
    if (count > 0)
    {
        std::vector<heif_item_id> ids(static_cast<std::size_t>(count));
        const int got = heif_image_handle_get_list_of_metadata_block_IDs(
            handle, "Exif", ids.data(), count);
        for (int i = 0; i < got; ++i)
        {
            const std::size_t size =
                heif_image_handle_get_metadata_size(handle, ids[i]);
            if (size < 8 || size > 64u * 1024u * 1024u)
                continue;

            std::vector<uint8_t> buffer(size);
            err = heif_image_handle_get_metadata(handle, ids[i], buffer.data());
            if (err.code != heif_error_Ok)
                continue;

            if (ImageIO::ParseExifOffsetBlock(buffer.data(), buffer.size(), out))
            {
                result = IMAGE_ERROR_OK;
                break;
            }
        }
    }

    heif_image_handle_release(handle);
    heif_context_free(ctx);
    return result;
}

// AVIF containers store AV1; heif/heic store HEVC. The bundled aom encoder
// plugin covers AV1; HEVC needs an x265-based encoder (not bundled).
static bool EndsWithAvif(const char* filename)
{
    std::string s(filename);
    if (s.size() < 5) return false;
    std::string ext = s.substr(s.size() - 5);
    for (auto& c : ext) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return ext == ".avif";
}

int HeifWrite(const char* filename, int width, int height,
              int channels, unsigned char* image)
{
    if (!filename || !image) {
        LOGE("HeifWrite: null parameter");
        return IMAGE_ERROR_NULL_POINTER;
    }
    if (width <= 0 || height <= 0) {
        LOGE("HeifWrite: invalid dimensions %dx%d", width, height);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    struct heif_context* ctx = heif_context_alloc();
    struct heif_image* heifImg = nullptr;

    heif_chroma chroma = (channels == 3) ? heif_chroma_interleaved_RGB
                                          : heif_chroma_interleaved_RGBA;
    struct heif_error err = heif_image_create(width, height, heif_colorspace_RGB,
                                               chroma, &heifImg);
    if (err.code != heif_error_Ok) {
        LOGE("HeifWrite: image create failed");
        heif_context_free(ctx);
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    int stride = 0;
    uint8_t* dstData = nullptr;
    heif_image_add_plane(heifImg, heif_channel_interleaved, width, height, 8);
    dstData = heif_image_get_plane(heifImg, heif_channel_interleaved, &stride);

    int rowBytes = width * channels;
    if (stride == rowBytes) {
        memcpy(dstData, image, rowBytes * height);
    } else {
        for (int y = 0; y < height; ++y)
            memcpy(dstData + y * stride, image + y * rowBytes, rowBytes);
    }

    struct heif_encoder* encoder = nullptr;
    heif_compression_format wanted = EndsWithAvif(filename)
        ? heif_compression_AV1 : heif_compression_HEVC;
    heif_context_get_encoder_for_format(ctx, wanted, &encoder);
    if (!encoder) {
        LOGE("HeifWrite: no %s encoder available",
             wanted == heif_compression_AV1 ? "AV1" : "HEVC");
        heif_image_release(heifImg);
        heif_context_free(ctx);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    heif_encoder_set_lossless(encoder, 0);
    heif_encoder_set_lossy_quality(encoder, 80);

    err = heif_context_encode_image(ctx, heifImg, encoder, nullptr, nullptr);
    if (err.code != heif_error_Ok) {
        LOGE("HeifWrite: encode failed 鈥?%s", err.message);
        heif_encoder_release(encoder);
        heif_image_release(heifImg);
        heif_context_free(ctx);
        return IMAGE_ERROR_FILE_WRITE_FAILED;
    }

    err = heif_context_write_to_file(ctx, filename);
    heif_encoder_release(encoder);
    heif_image_release(heifImg);
    heif_context_free(ctx);

    if (err.code != heif_error_Ok) {
        LOGE("HeifWrite: write failed 鈥?%s", err.message);
        return IMAGE_ERROR_FILE_WRITE_FAILED;
    }

    return IMAGE_ERROR_OK;
}



#else  // !HAS_LIBHEIF 鈥?stub implementations

int HeifRead(const char*, Image::ImageBuffer&)
{
    LOGE("HeifRead: libheif not available (rebuild with HAS_LIBHEIF)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

int HeifReadMetadata(const char*, Image::ImageMetadata&)
{
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

int HeifProbeBitDepth(const char*)
{
    return 0;
}

int HeifRead16(const char*, HeifImage16&, int)
{
    LOGE("HeifRead16: libheif not available (rebuild with HAS_LIBHEIF)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

int HeifWrite(const char*, int, int, int, unsigned char*)
{
    LOGE("HeifWrite: libheif not available (rebuild with HAS_LIBHEIF)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

#endif  // HAS_LIBHEIF
