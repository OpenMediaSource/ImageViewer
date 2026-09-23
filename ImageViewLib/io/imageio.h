#pragma once
#include <string>
#include <cstddef>
#include <memory>
#include "imagegif.h"
#include "imagetiff.h"

// ============================================================================
// Unified image I/O interface.
//
// ImageReader:  Probe and decode any supported image format.
// ImageWriter:  Encode raw pixel data to a file (format selected by extension).
//
// Supported formats (via stb_image):  JPEG, PNG, BMP, TGA, PSD, HDR
// Supported formats (native):         TIFF, PPM/PGM/PBM, GIF, XBM, XPM
// Supported formats (via libwebp):    WebP (when WITH_LIBWEBP is enabled)
// ============================================================================

namespace NsImageIO
{
    /**
     * @brief Universal image reader — detects format, parses header, decodes pixels.
     *
     * Usage:
     * @code
     *   ImageReader reader;
     *   if (reader.load("photo.jpg")) {
     *       unsigned char* data = nullptr;
     *       reader.readFrame(data);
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
        ImageReader(const std::string description) { m_desc = description; }
        virtual ~ImageReader() {
            if (m_gifHandle)  { GifUnload(m_gifHandle);   m_gifHandle  = nullptr; }
            if (m_tiffHandle) { TiffUnload(m_tiffHandle); m_tiffHandle = nullptr; }
        }

        /**
         * @brief Open a file and parse its header (no pixel decoding yet).
         * @param filename  Path to the image file.
         * @return true if the format was recognized and the header is valid.
         */
        virtual bool load(const std::string& filename);

        /// @name Metadata accessors (valid after successful load())
        /// @{
        virtual int getWidth() const { return m_width; }
        virtual int getHeight() const { return m_height; }
        virtual int getChannels() const { return m_channels; }
        virtual size_t getFileSize() const { return m_fileSize; }
        virtual std::string getFileName() const { return m_fileName; }
        /// @}

        /**
         * @brief Decode the first frame (convenience, equivalent to readFrame(0)).
         * @param buffer  [out] Set to decoded pixel data on success, NULL on failure.
         * @return IMAGE_ERROR_OK on success, negative error code on failure.
         */
        virtual int readFrame(unsigned char*& buffer);

        /**
         * @brief Unified frame decoder — reads frame 0 for all formats,
         *        and additional frames for GIF / multi-page TIFF.
         * @param index   0-based frame index (0 to getFrameCount()-1).
         * @param buffer  [out] Decoded pixel data.
         * @return IMAGE_ERROR_OK on success.
         */
        virtual int readFrame(int index, unsigned char*& buffer);

        /**
         * @brief Return the total number of frames (single-frame images return 1).
         *        Must call load() first.
         */
        virtual int getFrameCount() const;

        /**
         * @brief Get the display delay of a frame in milliseconds.
         *        GIF returns Graphic Control Extension delay; others return 0.
         */
        virtual int getFrameDelay(int index) const;

    protected:
        int m_width = 0;
        int m_height = 0;
        int m_channels = 0;
        int m_format = 0;
        unsigned long long m_fileSize = 0;
        std::string m_fileName;
    private:
        std::string m_desc = "unknown";
        GifHandle  m_gifHandle  = nullptr;  // GIF session handle
        TiffHandle m_tiffHandle = nullptr;  // TIFF session handle
        // Owns the last stb_image-decoded buffer for THIS reader instance.
        // Per-instance (not function-local static): two readers decoding via
        // the stb fallback no longer free each other's buffers, and the
        // buffer dies with the reader.
        std::shared_ptr<unsigned char> m_ownBuf = nullptr;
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
     *   writer.write("output.png", pixels, width, height, 4);
     * @endcode
     */
    class ImageWriter {
    public:
        ImageWriter() {}
        /**
         * @param description  Format hint (e.g. "png", "jpeg", "tiff").
         *                     If empty, format is inferred from file extension.
         */
        ImageWriter(const std::string description) { m_desc = description; }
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
        virtual bool write(const std::string& filename,
            const unsigned char* data, int width, int height, int channels);
    private:
        std::string m_desc = "unknown";
    };
}
