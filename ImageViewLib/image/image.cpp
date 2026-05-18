#include <math.h>
#include <string.h>
#include <assert.h>
#include "image.h"
#include "imageinfo.h"
#include "imageutils.h"
#include "imagepixel.h"
#include "imagestb.h"
#include "imagedefines.h"
#include "imagefmttrans.h"
#include "imagecstrans.h"
#include "imagescale.h"
#include "log.h"
namespace NsImage
{
    static int readFileToMem(const char *filename, int size, unsigned char *image)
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
        FILE *fd = fopen(filename, "rb");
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
    static int writeMemToFile(const char *filename, int size, unsigned char *image)
    {
        if (image == nullptr)
        {
            LOGE("image ptr is null");
            return -1;
        }
        FILE *fd = fopen(filename, "wb");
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
    int ImRead(std::string path, int width, int height, int format, unsigned char *&image)
    {
        static std::shared_ptr<unsigned char> im_shared_buf = nullptr;
        int requireSize = caculateImageSize(width, height, format);
        assert(requireSize != 0);
        if (image)
        {
            image = (uint8_t *)malloc(requireSize);
        }
        else
        {

            uint32_t malloc_size = MALLOC_SIZE(image);
            if (malloc_size < requireSize)
            {
                image = (uint8_t *)realloc(image, requireSize);
                printf("buffer remolloc=%p\n", image);
            }
        }
        if (im_shared_buf == nullptr)
        {
            im_shared_buf = std::make_shared<unsigned char>(image, [](char *p)
                                                            {
                if (p)
                {
                    free(p);
                    p = NULL;
                } });
        }
        else
        {
            im_shared_buf.reset(image, [](unsigned char *p)
                                {
                if (p)
                {
                    free(p);
                    p = NULL;
                } });
        }
        return readFileToMem(path.c_str(), requireSize, image);
    }
    int ImWrite(std::string path, int width, int height, int format, unsigned char *image)
    {
        int requireSize = caculateImageSize(width, height, format);
        assert(requireSize != 0);
        return writeMemToFile(path.c_str(), requireSize, image);
    }
    Mat ImRead(std::string path, int format = IMAGE_FORMAT_NONE)
    {
        std::string subfix = getFileExtension(path);
        if (format == IMAGE_FORMAT_JPEG || subfix.compare("jpg") == 0 || subfix.compare("jpeg") == 0)
        {
            unsigned char *data = NULL;
            JPEG_INFO_HEADER header = {0};
            JpegRead(path.c_str(), data, &header);
            Mat image(header.width, header.height, header.channels, CV_8U, data);
            return image;
        }
        else if (format == IMAGE_FORMAT_PPM || subfix.compare("ppm") == 0)
        {
            unsigned char *data = NULL;
            PPM_INFO_HEADER header = {};
            PPMRead(path.c_str(), data, &header);
            Mat image(header.width, header.height, header.channels, CV_8U, data);
            return image;
        }
        else if (format == IMAGE_FORMAT_PGM || subfix.compare("pgm") == 0)
        {
            unsigned char *data = NULL;
            PPM_INFO_HEADER header = {};
            PPMRead(path.c_str(), data, &header);
            Mat image(header.width, header.height, header.channels, CV_8U, data);
            return image;
        }
        else if (format == IMAGE_FORMAT_PBM || subfix.compare("pbm") == 0)
        {
            unsigned char *data = NULL;
            PPM_INFO_HEADER header = {};
            PPMRead(path.c_str(), data, &header);
            Mat image(header.width, header.height, header.channels, CV_8U, data);
            return image;
        }
        else if (format == IMAGE_FORMAT_BMP || subfix.compare("bmp") == 0)
        {
            unsigned char *data = NULL;
            int width = 0, height = 0, channels = 0;
            BmpRead(path.c_str(), width, height, channels, data);
            Mat image(width, height, channels, CV_8U, data);
            return image;
        }
        else if (format == IMAGE_FORMAT_ICO || subfix.compare("tiff") == 0)
        {
            unsigned char *data = NULL;
            TIFF_INFO_HEADER header = {};
            TiffRead(path.c_str(), data, &header);
            Mat image(header.width, header.height, header.channels, CV_8U, data);
            return image;
        }
        return Mat(0, 0, 0);
    }
    static bool isSupportedFormat(int format)
    {
        return (
            format == IMAGE_FORMAT_RGB24 ||
            format == IMAGE_FORMAT_RGBA ||
            format == IMAGE_FORMAT_AYUV ||
            format == IMAGE_FORMAT_YUY2 ||
            format == IMAGE_FORMAT_RAW8_RGGB ||
            format == IMAGE_FORMAT_RAW8_RGGB ||
            format == IMAGE_FORMAT_RAW8_GRBG ||
            format == IMAGE_FORMAT_RAW8_BGGR ||
            format == IMAGE_FORMAT_RAW8_GBRG);
    }
    static int mapToMatFormat(int csformat)
    {
        MatFormat format = CV_FMT_RGBA;
        switch (csformat)
        {
        case IMAGE_FORMAT_RGBA:
            format = CV_FMT_RGBA;
            break;
        case IMAGE_FORMAT_RGB24:
            format = CV_FMT_RGB24;
            break;
        case IMAGE_FORMAT_AYUV:
            format = CV_FMT_AYUV;
            break;
        case IMAGE_FORMAT_YUY2:
            format = CV_FMT_YUYV;
            break;
        case IMAGE_FORMAT_RAW8_RGGB:
            format = CV_FMT_BAYER_RGGB;
            break;
        case IMAGE_FORMAT_RAW8_GRBG:
            format = CV_FMT_BAYER_GRBG;
            break;
        case IMAGE_FORMAT_RAW8_GBRG:
            format = CV_FMT_BAYER_GBRG;
            break;
        default:
            LOGE("not supported format %s", mapFormatToString(format).c_str());
            break;
        }
        return format;
    }
    Mat ImRead(std::string path, int width, int height, int format)
    {
        unsigned char *data = NULL;
        // Only support some RGB format and YUV format
        if (isSupportedFormat(format))
        {
            ImRead(path, width, height, format, data);
            MatFormat matFormat = (MatFormat)mapToMatFormat(format);
            Mat image(width, height, matFormat, data);
            return image;
        }
        else
        {
            LOGE("not supported format %s", mapFormatToString(format).c_str());
            return Mat(0, 0, 0);
        }
    }
    void ImWrite(std::string path, Mat image, int format = IMAGE_FORMAT_NONE)
    {
        std::string subfix = getFileExtension(path);
        unsigned char *data = image.data();
        if (format == IMAGE_FORMAT_NONE)
        {
            int size = image.rows() * image.cols() * image.channels();
            writeMemToFile(path.c_str(), size, data);
        }
        else if (format == IMAGE_FORMAT_JPEG || subfix.compare("jpg") == 0 || subfix.compare("jpeg") == 0)
        {
            JPEG_INFO_HEADER header = {0};
            header.width = image.rows();
            header.width = image.cols();
            JpegWrite(path.c_str(), data, &header);
        }
        else if (format == IMAGE_FORMAT_PPM || subfix.compare("ppm") == 0)
        {
            PPM_INFO_HEADER header = {};
            header.type = PPMType_FMT_P6;
            header.width = image.rows();
            header.height = image.cols();
            PPMWrite(path.c_str(), data, &header);
        }
        else if (format == IMAGE_FORMAT_PGM || subfix.compare("pgm") == 0)
        {
            PPM_INFO_HEADER header = {};
            header.type = PPMType_FMT_P5;
            header.width = image.rows();
            header.height = image.cols();
            PPMWrite(path.c_str(), data, &header);
        }
        else if (format == IMAGE_FORMAT_PBM || subfix.compare("pbm") == 0)
        {
            PPM_INFO_HEADER header = {};
            header.type = PPMType_FMT_P4;
            header.width = image.rows();
            header.height = image.cols();
            PPMWrite(path.c_str(), data, &header);
        }
        else if (format == IMAGE_FORMAT_BMP || subfix.compare("bmp") == 0)
        {
            int width = image.rows();
            int height = image.cols();
            int channels = image.channels();
            BmpWrite(path.c_str(), width, height, channels, data);
        }
        else if (format == IMAGE_FORMAT_ICO || subfix.compare("tiff") == 0)
        {
            unsigned char *data = NULL;
            TIFF_INFO_HEADER header = {};
            header.width = image.rows();
            header.height = image.cols();
            header.channels = image.channels();
            TiffWrite(path.c_str(), data, &header);
        }
    }
    Mat ImCopy(Mat image)
    {
        return image.clone();
    }
    Mat ImClip(Mat image, Rect rect)
    {
        Mat img(image, rect.x, rect.x + rect.w, rect.y, rect.y + rect.h);
        return img;
    }
    Mat ImFlip(Mat image)
    {
    }
    int ImSplit(Mat image, Mat &out, int chanel_idx)
    {
        int width = image.rows();
        int height = image.cols();
        int chan = image.channels();
        for (int i = 0; i < width; i++)
            for (int j = 0; j < height; j++)
                out.at<unsigned char>(i, j) = image.at<unsigned char>(i, j, chanel_idx);
        return 0;
    }
    Mat ImMerge(Mat src, Mat dst)
    {
        int width = dst.rows();
        int height = dst.cols();
        int chan = dst.channels();
        Mat img = dst.clone();
        for (int i = 0; i < width; i++)
            for (int j = 0; j < height; j++)
                for (int k = 0; k < chan; k++)
                {
                    int dstVal = dst.at<unsigned char>(i, j, k);
                    int srcVal = src.at<unsigned char>(i, j, k);
                    int val = (srcVal + dstVal) / 2;
                    dst.at<unsigned char>(i, j, k) = val;
                }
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
    int ImConvert(Mat src, Mat dst, MatCsTransFlags flags)
    {
        switch (flags)
        {
        case CV_TRANS_UNKOWN:
            /* code */
            break;
        case CV_TRANS_RGB_TO_XYZ:
        {
            assert(src.format() == CV_FMT_RGB24 || src.format() == CV_FMT_RGBA);
            assert(src.channels() == dst.channels());
            assert(dst.depth() == CV_32F);
            RGBToXYZConverter converter;
            for (int i = 0; i < src.rows(); i++)
                for (int j = 0; j < src.cols(); j++)
                {
                    unsigned char r = src.at<unsigned char>(i, j, 0);
                    unsigned char g = src.at<unsigned char>(i, j, 1);
                    unsigned char b = src.at<unsigned char>(i, j, 2);
                    Eigen::Vector3d rgb(r, g, b);
                    Eigen::Vector3d xyz = converter.rgbToXYZ(rgb);
                    dst.at<float>(i, j, 0) = (float)xyz.x();
                    dst.at<float>(i, j, 1) = (float)xyz.y();
                    dst.at<float>(i, j, 2) = (float)xyz.z();
                }
        }
        /* code */
        break;
        case CV_TRANS_XYZ_TO_RGB:
        {
            assert(src.format() == CV_FMT_RGB24 || src.format() == CV_FMT_RGBA);
            assert(src.channels() == dst.channels());
            assert(src.depth() == CV_32F);
            RGBToXYZConverter converter;
            for (int i = 0; i < src.rows(); i++)
                for (int j = 0; j < src.cols(); j++)
                {
                    float x = src.at<float>(i, j, 0);
                    float y = src.at<float>(i, j, 1);
                    float z = src.at<float>(i, j, 2);
                    Eigen::Vector3d xyz(x, y, z);
                    Eigen::Vector3d rgb = converter.xyzToRGB(xyz);
                    dst.at<unsigned char>(i, j, 0) = 255 * rgb.x();
                    dst.at<unsigned char>(i, j, 1) = 255 * rgb.y();
                    dst.at<unsigned char>(i, j, 2) = 255 * rgb.z();
                }
        }
        break;
        default:
            break;
        }
    }
    int ImConvert(int width, int height, int srcFormat, unsigned char *src, int dstFormat, unsigned char *dst)
    {
        if (isYUVFormat(srcFormat) && isRGBFormat(dstFormat))
        {
            if (yuv_to_rgb(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("yuv to rgb transfer failed");
                return -1;
            }
        }
        else if (isYUVFormat(srcFormat) && isYUVFormat(dstFormat))
        {
            if (yuv_to_yuv(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("yuv to rgb transfer failed");
                return -1;
            }
        }
        else if (isRGBFormat(srcFormat) && isYUVFormat(dstFormat))
        {
            if (rgb_to_yuv(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("yuv to rgb transfer failed");
                return -1;
            }
        }
        else if (isRGBFormat(srcFormat) && isRGBFormat(dstFormat))
        {
            if (rgb_to_rgb(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("rgb to rgb transfer failed");
                return -1;
            }
        }
        else if (isRGBFormat(srcFormat) && isRAWFormat(dstFormat))
        {
            if (rgb_to_raw(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("rgb to raw transfer failed");
                return -1;
            }
        }
        else if (isRAWFormat(srcFormat) && isRGBFormat(dstFormat))
        {
            if (raw_to_rgb(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("rgb to rgb transfer failed");
                return -1;
            }
        }
        else if (isRAWFormat(srcFormat) && isRAWFormat(dstFormat))
        {
            if (raw_to_raw(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("rgb to rgb transfer failed");
                return -1;
            }
        }
        else
        {
            LOGE("transfer src format %s to dst format %s not supported",
                 mapFormatToString(srcFormat).c_str(), mapFormatToString(dstFormat).c_str());
            return -1;
        }
        return 0;
    }
    int ImScale(int srcW, int srcH, unsigned char *src, int dstW, int dstH, int format, unsigned char *dst)
    {
        return image_scale(src, srcW, srcH, dst, dstW, dstH, format);
    }

    int ImProbe(std::string path, int& width, int& height, int& format, unsigned long& size)
    {
        int ret = -1;
        auto info = imageinfo::parse<imageinfo::FilePathReader>(path);
        width = info.size().width;
        height = info.size().height;
        size = getFileSize(path);
        int kformat = info.format();
        switch (kformat)
        {
        case imageinfo::kFormatUnknown: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatAvif: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatBmp: { format = IMAGE_FORMAT_BMP; }break;
        case imageinfo::kFormatCur: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatDds: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatGif: { format = IMAGE_FORMAT_GIF; }break;
        case imageinfo::kFormatHdr: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatHeic: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatIcns: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatIco: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatJ2k: { format = IMAGE_FORMAT_JPEG; }break;
        case imageinfo::kFormatJp2: { format = IMAGE_FORMAT_JPEG; }break;
        case imageinfo::kFormatJph: { format = IMAGE_FORMAT_JPEG; }break;
        case imageinfo::kFormatJpx: { format = IMAGE_FORMAT_JPEG; }break;
        case imageinfo::kFormatJpeg: { format = IMAGE_FORMAT_JPEG; }break;
        case imageinfo::kFormatKtx: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatPng: { format = IMAGE_FORMAT_PNG; }break;
        case imageinfo::kFormatPsd: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatQoi: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatTiff: { format = IMAGE_FORMAT_ICO; }break;
        case imageinfo::kFormatWebp: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatTga: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatPpm: { format = IMAGE_FORMAT_PPM; }break;
        case imageinfo::kFormatPgm: { format = IMAGE_FORMAT_PGM; }break;
        case imageinfo::kFormatPbm: { format = IMAGE_FORMAT_PBM; }break;
        default:
            break;
        }
        ret = (format != IMAGE_FORMAT_NONE ? 0 : -1);
        return ret;
    }
};