#pragma once
#include <string>
#include <cstddef>
#include <memory>
#include "imagebuffer.h"
#include "imagegif.h"
#include "imagetiff.h"
#include "imageheif.h"

// ============================================================================
// Unified image I/O interface.
//
// ImageReader:  Probe and decode any supported image format.
// ImageWriter:  Encode raw pixel data to a file (format selected by extension).
//
// Supported formats (via stb_image):  JPEG, PNG, BMP, TGA, PSD, HDR
// Supported formats (native):         TIFF, PPM/PGM/PBM, GIF, XBM, XPM
// Supported formats (via libwebp):    WebP (when WITH_LIBWEBP is enabled)
// High-bit-depth (10/12-bit):         HEIF/AVIF via ReadFrame16/Write16
//                                     (ImageBuffer bitDepth > 8 + ImageColorInfo)
// ============================================================================

namespace ImageIO
{
    /**
     * @brief Universal image reader — detects format, parses header, decodes pixels.
     *
     * Usage:
     * @code
     *   ImageReader reader;
     *   if (reader.load("photo.jpg")) {
     *       unsigned char* data = nullptr;
     *       reader.ReadFrame(data);
     *       // use data (width, height, channels from getWidth/Height/Channels)
     *   }
     * @endcode
     *
     * The decoded pixel buffer is owned by the reader.  Use getBufferOwner()
     * to share ownership with a Mat or other long-lived container.
     */
    class ImageReader {
    public:
        ImageReader() {}
        ImageReader(const std::string description) { desc_ = description; }
        virtual ~ImageReader() {
            if (gifHandle_)  { GifUnload(gifHandle_);   gifHandle_  = nullptr; }
            if (tiffHandle_) { TiffUnload(tiffHandle_); tiffHandle_ = nullptr; }
        }

        /**
         * @brief Open a file and parse its header (no pixel decoding yet).
         * @param filename  Path to the image file.
         * @return true if the format was recognized and the header is valid.
         */
        virtual bool Load(const std::string& filename);

        /// @name Metadata accessors (valid after successful load())
        /// @{
        virtual int getWidth() const { return width_; }
        virtual int getHeight() const { return height_; }
        virtual int getChannels() const { return channels_; }
        virtual size_t GetFileSize() const { return fileSize_; }
        virtual std::string GetFileName() const { return fileName_; }
        /// Bits per channel probed during Load() (8 for non-HBD formats).
        virtual int GetBitsPerChannel() const { return bitsPerChannel_; }
        /// True when the file carries more than 8 bits per channel.
        virtual bool IsHighBitDepth() const { return bitsPerChannel_ > 8; }
        /// @}

        /**
         * @brief Decode the first frame (convenience, equivalent to ReadFrame(0)).
         * @param buffer  [out] Set to decoded pixel data on success, NULL on failure.
         * @return IMAGE_ERROR_OK on success, negative error code on failure.
         */
        virtual int ReadFrame(unsigned char*& buffer);

        /**
         * @brief Zero-copy frame decoder into an ImageBuffer.
         * @param index  0-based frame index (0 to GetFrameCount()-1).
         * @param out    [out] Decoded pixels plus their lifetime owner.
         * @return IMAGE_ERROR_OK on success.
         */
        virtual int ReadFrame(int index, Image::ImageBuffer& out);

        /**
         * @brief Compatibility overload returning a borrowed pointer.
         *        The pixels stay valid until the next ReadFrame() on this reader.
         * @param index   0-based frame index.
         * @param buffer  [out] Borrowed pixel data (do not free).
         * @return IMAGE_ERROR_OK on success.
         */
        virtual int ReadFrame(int index, unsigned char*& buffer);

        /**
         * @brief Return the total number of frames (single-frame images return 1).
         *        Must call load() first.
         */
        virtual int GetFrameCount() const;

        /**
         * @brief Get the display delay of a frame in milliseconds.
         *        GIF returns Graphic Control Extension delay; others return 0.
         */
        virtual int GetFrameDelay(int index) const;

        /**
         * @brief Decode the primary image at its native bit depth (10/12-bit).
         *
         * Only HEIF/AVIF are supported here; other formats and 8-bit sources
         * return IMAGE_ERROR_FORMAT_NOT_SUPPORTED.  The result is an
         * ImageBuffer with bitDepth > 8: interleaved uint16_t samples,
         * right-aligned to bitDepth, rows addressed via stride/Row16().
         * @param index              Frame index; only 0 (primary image) is valid.
         * @param out                [out] Samples, dimensions and bitDepth.
         * @param color              [out] Optional NCLX / HDR description.
         * @param preferredChannels  3 (RGB) or 4 (RGBA); default 4.
         * @return IMAGE_ERROR_OK on success.
         */
        virtual int ReadFrame16(int index, Image::ImageBuffer& out,
                                Image::ImageColorInfo* color = nullptr,
                                int preferredChannels = 4);

        /// Convenience overload decoding the primary image (index 0).
        virtual int ReadFrame16(Image::ImageBuffer& out,
                                Image::ImageColorInfo* color = nullptr,
                                int preferredChannels = 4);

    protected:
        int width_ = 0;
        int height_ = 0;
        int channels_ = 0;
        int format_ = 0;
        int bitsPerChannel_ = 8;
        unsigned long long fileSize_ = 0;
        std::string fileName_;
    private:
        std::string desc_ = "unknown";
        GifHandle  gifHandle_  = nullptr;  // GIF session handle
        TiffHandle tiffHandle_ = nullptr;  // TIFF session handle
        // Keeps the last decoded frame alive for the compatibility pointer
        // overload.  Per-instance so readers never free each other's pixels.
        Image::ImageBuffer lastFrame_;
    };

    /**
     * @brief Universal image writer — encodes raw pixels to a file.
     *
     * The output format is selected by file extension (.png, .jpg, .bmp,
     * .tiff, .ppm, .pgm, .pbm, .gif, .xbm, .xpm, .webp) or by passing a
     * format hint to the constructor.
     *
     * Usage:
     * @code
     *   ImageWriter writer("png");
     *   writer.Write("output.png", pixels, width, height, 4);
     * @endcode
     */
    class ImageWriter {
    public:
        ImageWriter() {}
        /**
         * @param description  Format hint (e.g. "png", "jpeg", "tiff").
         *                     If empty, format is inferred from file extension.
         */
        ImageWriter(const std::string description) { desc_ = description; }
        virtual ~ImageWriter() = default;

        /**
         * @brief Encode and write pixel data to a file.
         * @param filename  Output file path.
         * @param data      Row-major interleaved pixel data, 8-bit per channel.
         * @param width     Image width in pixels.
         * @param height    Image height in pixels.
         * @param channels  Number of channels (1, 3, or 4).
         * @return true on success, false on failure.
         */
        virtual bool Write(const std::string& filename,
            const unsigned char* data, int width, int height, int channels);

        /**
         * @brief Encode an ImageBuffer.  Non-tightly-packed buffers are
         *        copied row by row into a temporary tight buffer first.
         *
         * Buffers with bitDepth > 8 are dispatched to Write16() (AVIF only);
         * all other formats are 8-bit.
         * @param filename  Output file path.
         * @param image     Pixels plus dimensions/stride/owner.
         * @return true on success, false on failure.
         */
        virtual bool Write(const std::string& filename,
            const Image::ImageBuffer& image);

        /**
         * @brief Whether 10/12-bit HEIF/AVIF writing is available.
         *
         * Mirrors HeifWrite16Supported(): AVIF needs the bundled AV1 encoder;
         * HEVC (HEIF/HEIC) has no bundled encoder.
         */
        static bool SupportsHighBitDepthWrite();

        /**
         * @brief Encode 10/12-bit samples to an AVIF file.
         *
         * Samples are interleaved, tightly packed uint16_t right-aligned to
         * options->bit_depth (e.g. 0..1023 for 10-bit).  Only `.avif` output
         * is supported; pass nullptr options for SDR BT.709 10-bit defaults.
         * @return true on success, false on failure.
         */
        virtual bool Write16(const std::string& filename, int width, int height,
            const uint16_t* samples,
            const HeifWrite16Options* options = nullptr);

        /**
         * @brief Encode a high-bit-depth ImageBuffer (bitDepth > 8) to AVIF.
         *
         * When `options` is null the buffer's own bitDepth/channels and the
         * optional color description are used; otherwise `options` is passed
         * through.  Padded rows are repacked into a tight scratch buffer.
         */
        virtual bool Write16(const std::string& filename,
            const Image::ImageBuffer& image,
            const Image::ImageColorInfo* color = nullptr,
            const HeifWrite16Options* options = nullptr);
    private:
        std::string desc_ = "unknown";
    };
}
