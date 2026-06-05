#pragma once
#include <string>
#include <cstddef>
#include <memory>

// ============================================================================
// Unified image I/O interface.
//
// ImageReader:  Probe and decode any supported image format.
// ImageWriter:  Encode raw pixel data to a file (format selected by extension).
//
// Supported formats (via stb_image):  JPEG, PNG, BMP, TGA, PSD, HDR
// Supported formats (native):         TIFF, PPM/PGM/PBM, GIF, XBM, XPM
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
     *       reader.readData(data);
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
        virtual ~ImageReader() = default;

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
         * @brief Decode the image and return the raw pixel buffer.
         * @param buffer  [out] Set to decoded pixel data on success, NULL on failure.
         *                The pointer is valid as long as the reader exists (or until
         *                the next readData call).
         * @return IMAGE_ERROR_OK on success, negative error code on failure.
         */
        virtual int readData(unsigned char*& buffer);

        /**
         * @brief Get a shared ownership handle for the decoded buffer.
         *
         * Callers that need the buffer to outlive the reader (e.g. Mat objects)
         * should copy this shared_ptr.  The buffer is freed only when all
         * shared_ptr copies (including the reader's internal one) are destroyed.
         *
         * @return shared_ptr to the decoded pixel buffer, or nullptr.
         */
        std::shared_ptr<unsigned char> getBufferOwner() const { return m_shared_buf; }

    protected:
        int m_width = 0;
        int m_height = 0;
        int m_channels = 0;
        int m_format = 0;
        unsigned long long m_fileSize = 0;
        std::string m_fileName;
        std::shared_ptr<unsigned char> m_shared_buf;  ///< Owns the decoded pixel buffer
    private:
        std::string m_desc = "unknown";
    };

    /**
     * @brief Universal image writer — encodes raw pixels to a file.
     *
     * The output format is selected by file extension (.png, .jpg, .bmp,
     * .tiff, .ppm, .pgm, .pbm, .gif, .xbm, .xpm) or by passing a format
     * hint to the constructor.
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
