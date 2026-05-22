// ImageReader.h
// Abstract base class for reading various image formats.
// Provides interface to obtain basic information and read pixel data into an external buffer.
#pragma once
#include <string>
#include <cstddef>
#include <memory>
namespace NsImageIO
{
    /**
     * @brief Abstract reader for image files.
     *
     * Derived classes should implement format-specific loading and decoding.
     * Typical usage: call load() to open the file and parse metadata, then
     * call getWidth(), getHeight(), etc., and finally readData() to copy pixels.
     *
     */
     //******************StbRead Suppoted Format************************* */
     //   JPEG baseline & progressive (12 bpc/arithmetic not supported, same as stock IJG lib)
     //   PNG 1/2/4/8/16-bit-per-channel
     //   TGA (not sure what subset, if a subset)
     //   BMP non-1bpp, non-RLE
     //   PSD (composited view only, no extra channels, 8/16 bit-per-channel)

     //   GIF (*comp always reports as 4-channel)
     //   HDR (radiance rgbE format)
     //   PIC (Softimage PIC)
     //   PNM (PPM and PGM binary only)
     //******************StbRead Suppoted Format************************* */
    class ImageReader {
    public:
        ImageReader() {}
        ImageReader(const std::string description) {
            m_desc = description;
        }
        virtual ~ImageReader() = default;

        /**
         * @brief Load the image file and parse header information.
         * @param filename Path to the image file.
         * @return true on success, false on failure (e.g., file not found, unsupported format).
         */
        virtual bool load(const std::string& filename);

        /// @return Image width in pixels.
        virtual int getWidth() const { return m_width; }

        /// @return Image height in pixels.
        virtual int getHeight() const { return m_height; }

        /// @return Number of color channels (e.g., 1 for grayscale, 3 for RGB, 4 for RGBA).
        virtual int getChannels() const { return m_channels; }

        /// @return Size of the image file in bytes.
        virtual size_t getFileSize() const { return m_fileSize; }

        /// @return Name of the loaded file (without path, or as provided).
        virtual std::string getFileName() const { return m_fileName; }

        /**
         * @brief Decode the image and copy pixel data into an external buffer.
         * @param buffer Pointer to user-allocated memory large enough to hold all pixels.
         *               Required size = width * height * channels (bytes for 8‑bit per channel).
         * @return true on success, false if decoding fails or buffer is null.
         */
        virtual bool readData(unsigned char*& buffer);

    protected:
        // Metadata storage (to be filled during load())
        int m_width;
        int m_height;
        int m_channels;       // e.g., 1 (grayscale), 3 (RGB), 4 (RGBA)
        int m_format;
        unsigned long long m_fileSize;    // size of the JPEG file in bytes
        std::string m_fileName;
        std::shared_ptr<unsigned char> m_shared_buf;
    private:
        std::string m_desc = "unkown";
    };

    // ImageWriter.h
    // Abstract base class for writing images to files from raw pixel data.
    /**
     * @brief Abstract writer for image files.
     *
     * Derived classes implement format-specific encoding and file output.
     */
     //  int stbi_write_png(char const *filename, int w, int h, int comp, const void *data, int stride_in_bytes);
     //  int stbi_write_bmp(char const *filename, int w, int h, int comp, const void *data);
     //  int stbi_write_tga(char const *filename, int w, int h, int comp, const void *data);
     //  int stbi_write_jpg(char const *filename, int w, int h, int comp, const void *data, int quality);
     //  int stbi_write_hdr(char const *filename, int w, int h, int comp, const float *data);
    class ImageWriter {
    public:
        ImageWriter() {}
        ImageWriter(const std::string description) {
            m_desc = description;
        }
        virtual ~ImageWriter() = default;

        /**
         * @brief Write raw pixel data to an image file.
         * @param filename Output file path (extension determines format in concrete classes).
         * @param data     Pointer to raw pixel data (interleaved, 8‑bit per channel).
         * @param width    Image width in pixels.
         * @param height   Image height in pixels.
         * @param channels Number of channels (1, 3, or 4 typically).
         * @return true on success, false on error (e.g., cannot open file, unsupported parameters).
         */
        virtual bool write(const std::string& filename,
            const unsigned char* data,
            int width,
            int height,
            int channels);
    private:
        std::string m_desc = "unkown";
    };
}