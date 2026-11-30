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
 * @brief Owning or borrowed interleaved image buffer.
 *
 * ImageBuffer is a move-only handle.  When owner is non-null the buffer is
 * kept alive for as long as any ImageBuffer (or Mat created via
 * Mat::Adopt) references it.  When owner is null the buffer is a pure
 * non-owning view, intended only for immediate use (e.g. an encoder call).
 *
 * stride == 0 is normalised to TightStride(width, channels, bitDepth).
 *
 * bitDepth describes the significant bits per sample: values <= 8 mean one
 * byte per sample, values > 8 mean two bytes per sample (uint16_t, right
 * aligned to bitDepth, e.g. 0..1023 for 10-bit).  The default is 8, so all
 * existing 8-bit decoders keep their previous layout.
 */
struct ImageBuffer
{
    uint8_t* data = nullptr;
    size_t   size = 0;      // Valid bytes in data
    size_t   stride = 0;    // Bytes per row; 0 => TightStride(width, channels, bitDepth)
    int      width = 0;
    int      height = 0;
    int      channels = 0;
    int      bitDepth = 8;  // Significant bits per sample (8, 10, 12, 16)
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
            bitDepth = other.bitDepth;
            owner = std::move(other.owner);

            other.data = nullptr;
            other.size = 0;
            other.stride = 0;
            other.width = 0;
            other.height = 0;
            other.channels = 0;
            other.bitDepth = 8;
        }
        return *this;
    }

    /// Bytes per sample implied by a bit depth (0 when out of range).
    static int BytesPerSample(int bits)
    {
        if (bits <= 0 || bits > 16)
            return 0;
        return bits > 8 ? 2 : 1;
    }

    int BytesPerSample() const { return BytesPerSample(bitDepth); }

    bool IsHighBitDepth() const { return bitDepth > 8; }

    bool Valid() const
    {
        if (!data || width <= 0 || height <= 0 || channels <= 0)
            return false;

        if (BytesPerSample(bitDepth) == 0)
            return false;

        const size_t rowBytes = TightStride(width, channels, bitDepth);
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

    size_t RowBytes() const { return TightStride(width, channels, bitDepth); }

    uint8_t* Row(int y) const
    {
        if (!data || y < 0 || y >= height)
            return nullptr;
        return data + static_cast<size_t>(y) *
            (stride ? stride : RowBytes());
    }

    uint16_t* Row16(int y) const
    {
        return reinterpret_cast<uint16_t*>(Row(y));
    }

    uint16_t* Data16() const
    {
        return reinterpret_cast<uint16_t*>(data);
    }

    void Reset()
    {
        data = nullptr;
        size = 0;
        stride = 0;
        width = 0;
        height = 0;
        channels = 0;
        bitDepth = 8;
        owner.reset();
    }

    static size_t TightStride(int w, int ch, int bits = 8)
    {
        if (w <= 0 || ch <= 0)
            return 0;
        const int bytes = BytesPerSample(bits);
        if (bytes == 0)
            return 0;

        const size_t maxSize = std::numeric_limits<size_t>::max();
        const size_t width = static_cast<size_t>(w);
        const size_t channels = static_cast<size_t>(ch);
        if (channels > maxSize / width)
            return 0;
        const size_t samples = width * channels;
        if (static_cast<size_t>(bytes) > maxSize / samples)
            return 0;
        return samples * static_cast<size_t>(bytes);
    }

    static ImageBuffer Alloc(int w, int h, int ch, size_t rowStride = 0,
                             bool zero = false, int bits = 8)
    {
        ImageBuffer buf;
        const size_t rowBytes = TightStride(w, ch, bits);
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
        buf.bitDepth = bits;
        buf.owner = std::shared_ptr<void>(p, [](void* ptr) { std::free(ptr); });
        return buf;
    }

    static ImageBuffer Wrap(void* ptr, size_t bytes, int w, int h, int ch,
                            size_t rowStride = 0,
                            std::shared_ptr<void> owner = {},
                            int bits = 8)
    {
        ImageBuffer buf;
        if (!ptr || bytes == 0 || w <= 0 || h <= 0 || ch <= 0)
            return buf;

        const size_t rowBytes = TightStride(w, ch, bits);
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
        buf.bitDepth = bits;
        buf.owner = std::move(owner);
        return buf;
    }
};

} // namespace Image

#endif // __IMAGE_BUFFER_H__
