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

int RawRead(const char* filename, Image::ImageBuffer& out)
{
    out.Reset();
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

    rawProcessor.imgdata.params.output_bps = 8;
    ret = rawProcessor.dcraw_process();
    if (ret != LIBRAW_SUCCESS) {
        LOGE("RawRead: dcraw_process failed for %s -- %s", filename, libraw_strerror(ret));
        rawProcessor.recycle();
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    // LibRaw owns the processed RGB bitmap.  Hand it to ImageBuffer directly
    // instead of allocating a second buffer and memcpy'ing the pixels.
    libraw_processed_image_t* procImg = rawProcessor.dcraw_make_mem_image(&ret);
    if (!procImg || ret != LIBRAW_SUCCESS) {
        LOGE("RawRead: dcraw_make_mem_image failed for %s", filename);
        rawProcessor.recycle();
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    if (procImg->type != LIBRAW_IMAGE_BITMAP || procImg->colors != 3) {
        LOGE("RawRead: unexpected output type=%d colors=%d", procImg->type, procImg->colors);
        LibRaw::dcraw_clear_mem(procImg);
        rawProcessor.recycle();
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    if (procImg->bits != 8) {
        LOGE("RawRead: unexpected output bits=%d (expected 8)", procImg->bits);
        LibRaw::dcraw_clear_mem(procImg);
        rawProcessor.recycle();
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    // Use the processed bitmap's own dimensions, not imgdata.sizes.  LibRaw
    // swaps width/height in dcraw_make_mem_image() for 90/270-degree
    // orientations (S.flip & 4), so sizes.width/height stay pre-rotation and
    // would declare a transposed buffer for portrait RAW files.
    const int width  = static_cast<int>(procImg->width);
    const int height = static_cast<int>(procImg->height);
    if (width <= 0 || height <= 0) {
        LOGE("RawRead: invalid dimensions %dx%d", width, height);
        LibRaw::dcraw_clear_mem(procImg);
        rawProcessor.recycle();
        return IMAGE_ERROR_INVALID_SIZE;
    }

    std::shared_ptr<void> owner(procImg, [](void* p) {
        LibRaw::dcraw_clear_mem(static_cast<libraw_processed_image_t*>(p));
    });
    Image::ImageBuffer buf = Image::ImageBuffer::Wrap(
        procImg->data, static_cast<size_t>(procImg->data_size),
        width, height, procImg->colors, 0, std::move(owner));

    rawProcessor.recycle();

    if (!buf.Valid())
        return IMAGE_ERROR_INVALID_SIZE;

    out = std::move(buf);
    return IMAGE_ERROR_OK;
}

#else  // !HAS_LIBRAW -- stubs

int RawRead(const char*, Image::ImageBuffer&)
{
    LOGE("RawRead: LibRaw not available (rebuild with WITH_LIBRAW=ON)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

#endif  // HAS_LIBRAW
