#pragma once
#include <string>
#include <cstddef>
#include <memory>

namespace NsImageIO
{
    class ImageReader {
    public:
        ImageReader() {}
        ImageReader(const std::string description) { m_desc = description; }
        virtual ~ImageReader() = default;

        virtual bool load(const std::string& filename);
        virtual int getWidth() const { return m_width; }
        virtual int getHeight() const { return m_height; }
        virtual int getChannels() const { return m_channels; }
        virtual size_t getFileSize() const { return m_fileSize; }
        virtual std::string getFileName() const { return m_fileName; }

        // Returns IMAGE_ERROR_OK on success, negative error code on failure.
        // buffer is set to decoded pixel data; ownership is in m_shared_buf.
        virtual int readData(unsigned char*& buffer);

    protected:
        int m_width = 0;
        int m_height = 0;
        int m_channels = 0;
        int m_format = 0;
        unsigned long long m_fileSize = 0;
        std::string m_fileName;
    private:
        std::string m_desc = "unknown";
    };

    class ImageWriter {
    public:
        ImageWriter() {}
        ImageWriter(const std::string description) { m_desc = description; }
        virtual ~ImageWriter() = default;

        virtual bool write(const std::string& filename,
            const unsigned char* data, int width, int height, int channels);
    private:
        std::string m_desc = "unknown";
    };
}
