#include <math.h>
#include <string.h>
#include <assert.h>
#include "image.h"
#include "imageutils.h"
#include "imagepixel.h"
#include "imagestb.h"
#include "imagedefines.h"
#include "log.h"
namespace NsImage
{
    static int readFileToMem(const char* filename, int size, unsigned char* image)
    {
        if (image == nullptr)
        {
            LOGI("image ptr is null");
            return -1;
        }

        if (access(filename, F_OK))
        {
            LOGE("file %s not exsist", filename);
            return -1;
        }
        FILE* fd = fopen(filename, "rb");
        if (fd == NULL)
        {
            LOGE("open failed!");
            exit(1);
        }
        size_t read_size = fread(image, size, 1, fd);
        if (read_size < 0)
        {
            LOGI("read file %s failed", filename);
            return -2;
        }
        fclose(fd);
        return 0;
    }
    static int writeMemToFile(const char* filename, int size, unsigned char* image)
    {
        if (image == nullptr)
        {
            LOGE("image ptr is null");
            return -1;
        }
        FILE* fd = fopen(filename, "wb");
        if (fd == NULL)
        {
            LOGE("open file %s failed!", filename);
            exit(1);
        }
        size_t write_size = fwrite(image, size, 1, fd);
        if (write_size < 0)
        {
            LOGE("write file %s failed", filename);
            return -2;
        }
        fclose(fd);
        return 0;
    }
    int ImRead(std::string path, int width, int height, int format, unsigned char*& image)
    {
        static std::shared_ptr<unsigned char> im_shared_buf = nullptr;
        int requireSize = caculateImageSize(width, height, format);
        assert(requireSize != 0);
        if (image)
        {
            image = (uint8_t*)malloc(requireSize);
        }
        else
        {

            uint32_t malloc_size = MALLOC_SIZE(image);
            if (malloc_size < requireSize)
            {
                image = (uint8_t*)realloc(image, requireSize);
                printf("buffer remolloc=%p\n", image);
            }
        }
        if (im_shared_buf == nullptr)
        {
            im_shared_buf = std::make_shared<unsigned char>(image, [](char* p) {
                if (p)
                {
                    free(p);
                    p = NULL;
                }
                });
        }
        else
        {
            im_shared_buf.reset(image, [](unsigned char* p) {
                if (p)
                {
                    free(p);
                    p = NULL;
                }
                });
        }
        return readFileToMem(path.c_str(),requireSize,image);
    }
    int ImWrite(std::string path, int width, int height, int format, unsigned char* image)
    {
        int requireSize = caculateImageSize(width, height, format);
        assert(requireSize != 0);
        return writeMemToFile(path.c_str(),requireSize,image);
    }
    Mat ImRead(std::string path)
    {
        std::string subfix = getFileExtension(path);
        if (subfix.compare("jpg") == 0 || subfix.compare("jpeg") == 0)
        {
            unsigned char* data = NULL;
            JPEG_INFO_HEADER header = { 0 };
            JpegRead(path.c_str(), data, &header);
            Mat image(header.width, header.height, header.channels, CV_8U, data);
            return image;
        }
        else if (subfix.compare("ppm") == 0 || subfix.compare("pgm") == 0 || subfix.compare("pbm") == 0)
        {
            unsigned char* data = NULL;
            PPM_INFO_HEADER header = {};
            PPMRead(path.c_str(), data, &header);
            Mat image(header.width, header.height, header.channels, CV_8U, data);
            return image;
        }
        else if (subfix.compare("bmp") == 0)
        {
            unsigned char* data = NULL;
            PPM_INFO_HEADER header = {};
            PPMRead(path.c_str(), data, &header);
            Mat image(header.width, header.height, header.channels, CV_8U, data);
            return image;
        }
        else if (subfix.compare("tiff") == 0)
        {
            unsigned char* data = NULL;
            TIFF_INFO_HEADER header = {};
            TiffRead(path.c_str(), data, &header);
            Mat image(header.width, header.height, header.channels, CV_8U, data);
            return image;
        }
    }
    void ImWrite(std::string path, Mat image)
    {

    }
    Mat ImCopy(Mat image) {
        Mat img;
        return img;
    }
    Mat ImClip(Mat image, Rect rect) {
        Mat img;
        return img;
    }
    Mat ImFlip(Mat image) {}
    int ImSplit(Mat image, Mat& out, int channels) {
        return 0;
    }
    Mat ImMerge(Mat image0, Mat image1) {
        Mat img;
        return img;
    }
    Mat ImResize(Mat image, Rect size, int algrithm) {
        Mat img;
        return img;
    }
    Mat ImShrink(Mat image, int BorderSize)
    {
        Mat img;
        return img;
    }
    Mat ImExpand(Mat image, int BorderSize)
    {
        Mat img;
        return img;
    }
};