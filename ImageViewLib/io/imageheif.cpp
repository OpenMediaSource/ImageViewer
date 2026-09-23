#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <string>
#include <memory>
#include "log.h"
#include "imagedefines.h"
#include "imageheif.h"

// ============================================================================
// HEIF / AVIF I/O — libheif wrapper (optional, guarded by HAS_LIBHEIF).
// ============================================================================

#ifdef HAS_LIBHEIF
// Support both system-installed and bundled libheif include paths
#ifdef HAS_LIBHEIF_BUNDLED
#include <api/libheif/heif.h>
#else
#include <libheif/heif.h>
#endif

int HeifRead(const char* filename, int& width, int& height,
             int& channels, unsigned char*& image)
{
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
        LOGE("HeifRead: cannot open %s — %s", filename, err.message);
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

    width  = heif_image_handle_get_width(handle);
    height = heif_image_handle_get_height(handle);

    if (width <= 0 || height <= 0) {
        LOGE("HeifRead: invalid dimensions %dx%d", width, height);
        heif_image_handle_release(handle);
        heif_context_free(ctx);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    // Decode to RGBA (interleaved)
    struct heif_image* heifImg = nullptr;
    err = heif_decode_image(handle, &heifImg, heif_colorspace_RGB,
                             heif_chroma_interleaved_RGBA, nullptr);
    if (err.code != heif_error_Ok) {
        LOGE("HeifRead: decode failed for %s — %s", filename, err.message);
        heif_image_handle_release(handle);
        heif_context_free(ctx);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    int stride = 0;
    const uint8_t* srcData = heif_image_get_plane_readonly(heifImg,
        heif_channel_interleaved, &stride);

    channels = 4;

    // Buffer management: PpmRead pattern
    bool localBufOwner = (image == nullptr);
    if (localBufOwner) {
        image = (unsigned char*)malloc(width * height * 4);
        if (!image) {
            LOGE("HeifRead: malloc failed");
            heif_image_release(heifImg);
            heif_image_handle_release(handle);
            heif_context_free(ctx);
            return IMAGE_ERROR_OUT_OF_MEMORY;
        }
    }

    // Copy row by row (handles stride mismatch)
    int rowBytes = width * 4;
    if (stride == rowBytes) {
        memcpy(image, srcData, rowBytes * height);
    } else {
        for (int y = 0; y < height; ++y)
            memcpy(image + y * rowBytes, srcData + y * stride, rowBytes);
    }

    heif_image_release(heifImg);
    heif_image_handle_release(handle);
    heif_context_free(ctx);

    static std::shared_ptr<unsigned char> heifBuf = nullptr;
    if (localBufOwner)
        heifBuf = std::shared_ptr<unsigned char>(image, free);
    return IMAGE_ERROR_OK;
}

// AVIF containers store AV1; heif/heic store HEVC. The bundled aom encoder
// plugin covers AV1; HEVC needs an x265-based encoder (not bundled).
static bool endsWithAvif(const char* filename)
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
    heif_compression_format wanted = endsWithAvif(filename)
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
        LOGE("HeifWrite: encode failed — %s", err.message);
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
        LOGE("HeifWrite: write failed — %s", err.message);
        return IMAGE_ERROR_FILE_WRITE_FAILED;
    }

    return IMAGE_ERROR_OK;
}

#else  // !HAS_LIBHEIF — stub implementations

int HeifRead(const char*, int&, int&, int&, unsigned char*&)
{
    LOGE("HeifRead: libheif not available (rebuild with HAS_LIBHEIF)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

int HeifWrite(const char*, int, int, int, unsigned char*)
{
    LOGE("HeifWrite: libheif not available (rebuild with HAS_LIBHEIF)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

#endif  // HAS_LIBHEIF
