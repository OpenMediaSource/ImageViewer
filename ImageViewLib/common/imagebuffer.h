#ifndef __IMAGE_BUFFER_H__
#define __IMAGE_BUFFER_H__

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <memory>
#include <utility>

namespace Image
{

/**
 * @brief Owning or borrowed 8-bit interleaved image buffer.
 *
 * ImageBuffer is a move-only handle.  When owner is non-null the buffer is
 * kept alive for as long as any ImageBuffer (or Mat created via
 * Mat::Adopt) references it.  When owner is null the buffer is a pure
 * non-owning view, intended only for immediate use (e.g. an encoder call).
 *
 * stride == 0 is normalised to width * channels.
 */
struct ImageBuffer
{
    uint8_t* data = nullptr;
    size_t   size = 0;      // Valid bytes in data
    size_t   stride = 0;    // Bytes per row; 0 => width * channels
    int      width = 0;
    int      height = 0;
    int      channels = 0;
    std::shared_ptr<void> owner;

    ImageBuffer() = default;

    ImageBuffer(const ImageBuffer&) = delete;
    ImageBuffer& operator=(const ImageBuffer&) = delete;

    ImageBuffer(ImageBuffer&& other) noexcept
    {
        *this = std::move(other);
    }

    ImageBuffer& operator=(ImageBuffer&& other) noexcept
    {
        if (this != &other)
        {
            data = other.data;
            size = other.size;
            stride = other.stride;
            width = other.width;
            height = other.height;
            channels = other.channels;
            owner = std::move(other.owner);

            other.data = nullptr;
            other.size = 0;
            other.stride = 0;
            other.width = 0;
            other.height = 0;
            other.channels = 0;
        }
        return *this;
    }

    bool Valid() const
    {
        if (!data || width <= 0 || height <= 0 || channels <= 0)
            return false;

        const size_t rowBytes = TightStride(width, channels);
        const size_t rowStride = stride ? stride : rowBytes;
        if (rowBytes == 0 || rowStride < rowBytes)
            return false;

        if (static_cast<size_t>(height - 1) >
            (std::numeric_limits<size_t>::max() - rowBytes) / rowStride)
            return false;

        const size_t required = rowStride * static_cast<size_t>(height - 1) + rowBytes;
        return size >= required;
    }

    bool Owned() const { return owner != nullptr; }

    uint8_t* Row(int y) const
    {
        if (!data || y < 0 || y >= height)
            return nullptr;
        return data + static_cast<size_t>(y) * (stride ? stride : TightStride(width, channels));
    }

    void Reset()
    {
        data = nullptr;
        size = 0;
        stride = 0;
        width = 0;
        height = 0;
        channels = 0;
        owner.reset();
    }

    static size_t TightStride(int w, int ch)
    {
        if (w <= 0 || ch <= 0)
            return 0;
        return static_cast<size_t>(w) * static_cast<size_t>(ch);
    }

    static ImageBuffer Alloc(int w, int h, int ch, size_t rowStride = 0, bool zero = false)
    {
        ImageBuffer buf;
        const size_t rowBytes = TightStride(w, ch);
        if (rowBytes == 0 || h <= 0)
            return buf;

        if (rowStride == 0)
            rowStride = rowBytes;
        if (rowStride < rowBytes)
            return buf;

        if (static_cast<size_t>(h - 1) >
            (std::numeric_limits<size_t>::max() - rowBytes) / rowStride)
            return buf;

        const size_t total = rowStride * static_cast<size_t>(h - 1) + rowBytes;
        void* p = zero ? std::calloc(1, total) : std::malloc(total);
        if (!p)
            return buf;

        buf.data = static_cast<uint8_t*>(p);
        buf.size = total;
        buf.stride = rowStride;
        buf.width = w;
        buf.height = h;
        buf.channels = ch;
        buf.owner = std::shared_ptr<void>(p, [](void* ptr) { std::free(ptr); });
        return buf;
    }

    static ImageBuffer Wrap(void* ptr, size_t bytes, int w, int h, int ch,
                            size_t rowStride = 0,
                            std::shared_ptr<void> owner = {})
    {
        ImageBuffer buf;
        if (!ptr || bytes == 0 || w <= 0 || h <= 0 || ch <= 0)
            return buf;

        const size_t rowBytes = TightStride(w, ch);
        if (rowBytes == 0)
            return buf;
        if (rowStride == 0)
            rowStride = rowBytes;
        if (rowStride < rowBytes)
            return buf;

        if (static_cast<size_t>(h - 1) >
            (std::numeric_limits<size_t>::max() - rowBytes) / rowStride)
            return buf;

        const size_t required = rowStride * static_cast<size_t>(h - 1) + rowBytes;
        if (bytes < required)
            return buf;

        buf.data = static_cast<uint8_t*>(ptr);
        buf.size = bytes;
        buf.stride = rowStride;
        buf.width = w;
        buf.height = h;
        buf.channels = ch;
        buf.owner = std::move(owner);
        return buf;
    }
};

} // namespace Image

#endif // __IMAGE_BUFFER_H__

