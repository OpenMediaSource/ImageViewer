#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include "log.h"
#include "imagedefines.h"
#include "imageraw.h"

// ============================================================================
// Camera RAW I/O via LibRaw.
//
// Build: cmake -DWITH_LIBRAW=ON  (auto-detects system LibRaw or submodule)
// ============================================================================

#ifdef HAS_LIBRAW
#include "libraw/libraw.h"

int RawRead(const char* filename, int& width, int& height,
            int& channels, unsigned char*& image)
{
    if (!filename) {
        LOGE("RawRead: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    LibRaw rawProcessor;
    int ret = rawProcessor.open_file(filename);
    if (ret != LIBRAW_SUCCESS) {
        LOGE("RawRead: cannot open %s -- %s", filename, libraw_strerror(ret));
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }

    ret = rawProcessor.unpack();
    if (ret != LIBRAW_SUCCESS) {
        LOGE("RawRead: unpack failed for %s -- %s", filename, libraw_strerror(ret));
        rawProcessor.recycle();
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    ret = rawProcessor.dcraw_process();
    if (ret != LIBRAW_SUCCESS) {
        LOGE("RawRead: dcraw_process failed for %s -- %s", filename, libraw_strerror(ret));
        rawProcessor.recycle();
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    // Get processed image dimensions
    width    = rawProcessor.imgdata.sizes.width;
    height   = rawProcessor.imgdata.sizes.height;
    channels = 3;  // LibRaw dcraw_process outputs RGB

    if (width <= 0 || height <= 0) {
        LOGE("RawRead: invalid dimensions %dx%d", width, height);
        rawProcessor.recycle();
        return IMAGE_ERROR_INVALID_SIZE;
    }

    // Buffer management: PpmRead/WebpRead pattern
    bool localBufOwner = (image == nullptr);
    if (localBufOwner) {
        image = (unsigned char*)malloc(width * height * 3);
        if (!image) {
            rawProcessor.recycle();
            return IMAGE_ERROR_OUT_OF_MEMORY;
        }
    }

    // LibRaw outputs processed 8-bit RGB via dcraw_make_mem_image
    libraw_processed_image_t* procImg = rawProcessor.dcraw_make_mem_image(&ret);
    if (!procImg || ret != LIBRAW_SUCCESS) {
        LOGE("RawRead: dcraw_make_mem_image failed for %s", filename);
        if (localBufOwner) { free(image); image = nullptr; }
        rawProcessor.recycle();
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    if (procImg->type == LIBRAW_IMAGE_BITMAP && procImg->colors == 3) {
        memcpy(image, procImg->data, width * height * 3);
    } else {
        LOGE("RawRead: unexpected output type=%d colors=%d", procImg->type, procImg->colors);
        if (localBufOwner) { free(image); image = nullptr; }
        LibRaw::dcraw_clear_mem(procImg);
        rawProcessor.recycle();
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    LibRaw::dcraw_clear_mem(procImg);
    rawProcessor.recycle();

    static std::shared_ptr<unsigned char> rawBuf = nullptr;
    if (localBufOwner)
        rawBuf = std::shared_ptr<unsigned char>(image, free);
    return IMAGE_ERROR_OK;
}

#else  // !HAS_LIBRAW -- stubs

int RawRead(const char*, int&, int&, int&, unsigned char*&)
{
    LOGE("RawRead: LibRaw not available (rebuild with WITH_LIBRAW=ON)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

#endif  // HAS_LIBRAW
