#include <math.h>
#include <string.h>
#include <assert.h>
#include <vector>
#include "image.h"
#include "imageinfo.h"
#include "imageutils.h"
#include "imageio.h"
#include "imagepixel.h"
#include "imagedefines.h"
#include "imagefmttrans.h"
#include "imagecstrans.h"
#include "imagescale.h"
#include "imagerotate.h"
#include "imagedenoise.h"
#include "imageprocess.h"
#include "log.h"

// GPU-accelerated format conversion (requires OpenGL context)
#include "formatconv.h"
#include "glheadless.h"
#include <thread>

// Portable existence-check primitive (access/F_OK are POSIX; MSVC exposes
// _access in <io.h> and does not define F_OK).
#ifdef _WIN32
#  include <io.h>
#  ifndef F_OK
#    define F_OK 0
#  endif
#  define IV_ACCESS _access
#else
#  include <unistd.h>
#  define IV_ACCESS access
#endif

namespace NsImage
{
    using namespace NsFormat;
    static ImageError readFileToMem(const char* filename, int size, unsigned char* image)
    {
        if (image == nullptr)
        {
            LOGI("image ptr is null");
            return IMAGE_ERROR_NULL_POINTER;
        }

        if (IV_ACCESS(filename, F_OK))
        {
            LOGE("file %s not exsist", filename);
            return IMAGE_ERROR_FILE_NOT_FOUND;
        }
        FILE* fd = fopen(filename, "rb");
        if (fd == NULL)
        {
            LOGE("open failed!");
            return IMAGE_ERROR_FILE_OPEN_FAILED;
        }
        size_t read_size = fread(image, size, 1, fd);
        if (read_size <= 0)
        {
            LOGI("read file %s failed", filename);
            fclose(fd);
            return IMAGE_ERROR_FILE_READ_FAILED;
        }
        fclose(fd);
        return IMAGE_ERROR_OK;
    }
    static ImageError writeMemToFile(const char* filename, int size, unsigned char* image)
    {
        if (image == nullptr)
        {
            LOGE("image ptr is null");
            return IMAGE_ERROR_NULL_POINTER;
        }
        FILE* fd = fopen(filename, "wb");
        if (fd == NULL)
        {
            LOGE("open file %s failed!", filename);
            return IMAGE_ERROR_FILE_OPEN_FAILED;
        }
        size_t write_size = fwrite(image, size, 1, fd);
        if (write_size <= 0)
        {
            LOGE("write file %s failed", filename);
            fclose(fd);
            return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
        fclose(fd);
        return IMAGE_ERROR_OK;
    }
    int ImRead(std::string path, int width, int height, int format, unsigned char*& image)
    {
        static std::shared_ptr<unsigned char> im_shared_buf = nullptr;
        int requireSize = caculateImageSize(width, height, format);
        if (requireSize <= 0)
        {
            // File formats (PNG/JPEG/XBM/..., bits==-1 in formatStringMap)
            // have no fixed raw pixel size — this overload only accepts raw
            // pixel formats (YUV/RGB/RAW/BAYER).  Error out instead of
            // asserting: batch/tools callers probe file formats too.
            LOGE("ImRead: format %s has no fixed raw size (%dx%d)",
                 NsFormat::mapFormatToString(format).c_str(), width, height);
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }
        bool internalAlloc = (image == NULL);
        if (internalAlloc)
        {
            image = (uint8_t*)malloc(requireSize);
            if (image == nullptr)
            {
                LOGE("malloc failed, requireSize=%d", requireSize);
                return IMAGE_ERROR_OUT_OF_MEMORY;
            }
        }

        // Read data BEFORE transferring ownership. If the read fails we free
        // only internally-allocated buffers; caller-owned buffers are untouched.
        int ret = readFileToMem(path.c_str(), requireSize, image);
        if (ret != IMAGE_ERROR_OK)
        {
            if (internalAlloc) { free(image); image = nullptr; }
            return ret;
        }

        // Transfer ownership on success — the caller gets a raw pointer while
        // im_shared_buf guarantees lifetime until the next ImRead or exit.
        if (internalAlloc)
            im_shared_buf = std::shared_ptr<unsigned char>(image, free);
        return IMAGE_ERROR_OK;
    }
    Mat ImRead(std::string path)
    {
        NsImageIO::ImageReader reader;
        if (!reader.load(path))
        {
            LOGE("ImRead: failed to load header for %s", path.c_str());
            return Mat(0, 0, 0);
        }

        unsigned char* data = NULL;
        int ret = reader.readFrame(data);
        if (ret != IMAGE_ERROR_OK)
        {
            LOGE("ImRead: failed to decode %s (error %d: %s)",
                 path.c_str(), ret, ImageErrorToString(ret));
            return Mat(0, 0, 0);
        }

        int width = reader.getWidth();
        int height = reader.getHeight();
        int channels = reader.getChannels();
        if (width <= 0 || height <= 0 || channels <= 0 || data == NULL)
        {
            LOGE("ImRead: invalid decode result for %s (%dx%d, %d ch)",
                 path.c_str(), width, height, channels);
            return Mat(0, 0, 0);
        }

        // Gray + alpha (stb_image comp==2, 2-sample TIFF) has no matching
        // Mat format.  Wrapping it as RGBA would make clone() read 4 B/px
        // from a 2 B/px buffer (heap over-read), so expand to RGBA instead.
        if (channels == 2)
        {
            const size_t npix = static_cast<size_t>(width) * static_cast<size_t>(height);
            std::vector<unsigned char> rgba(npix * 4);
            for (size_t i = 0; i < npix; ++i)
            {
                const unsigned char g = data[i * 2 + 0];
                const unsigned char a = data[i * 2 + 1];
                rgba[i * 4 + 0] = g;
                rgba[i * 4 + 1] = g;
                rgba[i * 4 + 2] = g;
                rgba[i * 4 + 3] = a;
            }
            Mat view(width, height, IMAGE_FORMAT_RGBA, rgba.data());
            return view.clone();
        }

        int format = (channels == 3 ? IMAGE_FORMAT_RGB24 : IMAGE_FORMAT_RGBA);
        format = (channels == 1 ? IMAGE_FORMAT_Y8 : format);
        // Own the pixels: wrap the reader-owned buffer as a non-owning view,
        // then deep-copy into a self-contained Mat.  Without the clone the
        // returned Mat would dangle as soon as the reader dies (TIFF/GIF
        // session buffers) or the next stb decode replaces the shared buffer.
        Mat view(width, height, format, data);
        return view.clone();
    }
    Mat ImRead(std::string path, int width, int height, int format)
    {
        unsigned char* data = NULL;
        if (ImRead(path, width, height, format, data) == IMAGE_ERROR_OK)
        {
            Mat view(width, height, format, data);
            return view.clone();
        }
        return Mat(0, 0, 0);
    }
    std::vector<Mat> ImReadAll(std::string path)
    {
        std::vector<Mat> frames;
        NsImageIO::ImageReader reader;
        if (!reader.load(path))
        {
            LOGE("ImReadAll: failed to load header for %s", path.c_str());
            return frames;
        }

        int count = reader.getFrameCount();
        for (int i = 0; i < count; ++i)
        {
            unsigned char* data = NULL;
            int ret = reader.readFrame(i, data);
            if (ret != IMAGE_ERROR_OK)
            {
                LOGE("ImReadAll: failed to decode frame %d of %s (error %d)",
                     i, path.c_str(), ret);
                continue;
            }

            int width  = reader.getWidth();
            int height = reader.getHeight();
            int channels = reader.getChannels();

            // Deep-copy: data from readFrame is owned by reader (freed when
            // reader goes out of scope).  We must copy into Mat-owned memory.
            if (channels == 2)
            {
                // Gray + alpha: expand to RGBA so downstream consumers (which
                // assume 1/3/4 channels) never index a 2-channel buffer as 4.
                const size_t npix = static_cast<size_t>(width) * static_cast<size_t>(height);
                std::vector<unsigned char> rgba(npix * 4);
                for (size_t k = 0; k < npix; ++k)
                {
                    const unsigned char g = data[k * 2 + 0];
                    const unsigned char a = data[k * 2 + 1];
                    rgba[k * 4 + 0] = g;
                    rgba[k * 4 + 1] = g;
                    rgba[k * 4 + 2] = g;
                    rgba[k * 4 + 3] = a;
                }
                Mat view(width, height, IMAGE_FORMAT_RGBA, rgba.data());
                frames.push_back(view.clone());
                continue;
            }

            size_t dataSize = static_cast<size_t>(width) * height * channels;
            Mat frame(width, height, channels);
            memcpy(frame.data(), data, dataSize);
            frames.push_back(std::move(frame));
        }
        return frames;
    }

    int ImWrite(std::string path, int width, int height,int format, unsigned char* image)
    {
        // Raw dump write: only raw pixel formats (YUV/RGB packed/RAW/BAYER)
        // have a fixed size.  File formats (and NONE) are rejected with an
        // error instead of asserting.
        if (format == IMAGE_FORMAT_NONE || NsFormat::isNormalFormat(format))
        {
            LOGE("unsupported format %s for raw write", NsFormat::mapFormatToString(format).c_str());
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }
        int requireSize = caculateImageSize(width, height, format);
        if (requireSize <= 0)
        {
            LOGE("ImWrite: format %s has no fixed raw size (%dx%d)",
                 NsFormat::mapFormatToString(format).c_str(), width, height);
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }
        return writeMemToFile(path.c_str(), requireSize, image);
    }
    int ImWrite(std::string path, Mat image, int format = IMAGE_FORMAT_NONE)
    {
        // Guard BEFORE touching data(): an empty Mat (failed/pending load)
        // used to abort here via Mat::data()'s assert(!empty()).
        if (image.empty())
        {
            LOGE("ImWrite: empty image for %s", path.c_str());
            return IMAGE_ERROR_EMPTY_IMAGE;
        }
        unsigned char* data = image.data();
        if (format == IMAGE_FORMAT_NONE)
        {
            NsImageIO::ImageWriter writer;
            writer.write(path, image.data(), image.cols(), image.rows(), image.channels());
        }
        else if (format == IMAGE_FORMAT_JPEG)
        {
            NsImageIO::ImageWriter writer("jpeg");
            writer.write(path, image.data(), image.cols(), image.rows(), image.channels());
        }
        else if (format == IMAGE_FORMAT_PPM )
        {
            NsImageIO::ImageWriter writer("ppm");
            writer.write(path, image.data(), image.cols(), image.rows(), image.channels());
        }
        else if (format == IMAGE_FORMAT_PGM )
        {
            NsImageIO::ImageWriter writer("pgm");
            writer.write(path, image.data(), image.cols(), image.rows(), image.channels());
        }
        else if (format == IMAGE_FORMAT_PBM )
        {
            NsImageIO::ImageWriter writer("pbm");
            writer.write(path, image.data(), image.cols(), image.rows(), image.channels());
        }
        else if (format == IMAGE_FORMAT_BMP )
        {
            NsImageIO::ImageWriter writer("bmp");
            writer.write(path, image.data(), image.cols(), image.rows(), image.channels());
        }
        else if (format == IMAGE_FORMAT_TIFF )
        {
            NsImageIO::ImageWriter writer("tiff");
            writer.write(path, image.data(), image.cols(), image.rows(), image.channels());
        }
        else if (format == IMAGE_FORMAT_PNG )
        {
            NsImageIO::ImageWriter writer("png");
            writer.write(path, image.data(), image.cols(), image.rows(), image.channels());
        }
        else if (format == IMAGE_FORMAT_GIF )
        {
            NsImageIO::ImageWriter writer("gif");
            writer.write(path, image.data(), image.cols(), image.rows(), image.channels());
        }
        else if (format == IMAGE_FORMAT_WEBP )
        {
            NsImageIO::ImageWriter writer("webp");
            if (!writer.write(path, image.data(), image.cols(), image.rows(), image.channels()))
                return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
        else if (format == IMAGE_FORMAT_XBM)
        {
            NsImageIO::ImageWriter writer("xbm");
            if (!writer.write(path, image.data(), image.cols(), image.rows(), image.channels()))
                return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
        else if (format == IMAGE_FORMAT_XPM)
        {
            NsImageIO::ImageWriter writer("xpm");
            if (!writer.write(path, image.data(), image.cols(), image.rows(), image.channels()))
                return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
        else if (format == IMAGE_FORMAT_HEIF)
        {
            NsImageIO::ImageWriter writer("heif");
            if (!writer.write(path, image.data(), image.cols(), image.rows(), image.channels()))
                return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
        else if (format == IMAGE_FORMAT_AVIF)
        {
            NsImageIO::ImageWriter writer("avif");
            if (!writer.write(path, image.data(), image.cols(), image.rows(), image.channels()))
                return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
        else if (!NsFormat::isNormalFormat(format))
        {
            int width = image.cols();
            int height = image.rows();
            int format = image.format();
            unsigned char* pImage = image.data();
            int requireSize = caculateImageSize(width, height, format);
            if (requireSize <= 0)
            {
                LOGE("ImWrite: format %s has no fixed raw size (%dx%d)",
                     NsFormat::mapFormatToString(format).c_str(), width, height);
                return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
            }
            return writeMemToFile(path.c_str(), requireSize, pImage);
        }
        else
        {
            LOGE("not supported format %s", mapFormatToString(format).c_str());
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }
        return 0;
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
        if (image.empty())
            return Mat();
        Mat result = image.clone();
        int rows = result.rows();
        int cols = result.cols();
        int channels = result.channels();
        for (int i = 0; i < rows / 2; i++)
        {
            for (int j = 0; j < cols; j++)
            {
                for (int c = 0; c < channels; c++)
                {
                    unsigned char temp = result.at<unsigned char>(i, j, c);
                    result.at<unsigned char>(i, j, c) = result.at<unsigned char>(rows - 1 - i, j, c);
                    result.at<unsigned char>(rows - 1 - i, j, c) = temp;
                }
            }
        }
        return result;
    }
    int ImSplit(Mat image, Mat& out, int chanel_idx)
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
            assert(src.format() == IMAGE_FORMAT_RGB24 || src.format() == IMAGE_FORMAT_RGBA);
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
            assert(src.format() == IMAGE_FORMAT_RGB24 || src.format() == IMAGE_FORMAT_RGBA);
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
        return 0;
    }
    int ImConvert(int width, int height, int srcFormat, unsigned char* src, int dstFormat, unsigned char* dst)
    {
#if 1
        // GPU-accelerated path: images > 1080p, RGBA output, GL context available
        static constexpr long long k1080pThreshold = 1920LL * 1080;
        if (dstFormat == IMAGE_FORMAT_RGBA &&
            static_cast<long long>(width) * height > k1080pThreshold)
        {
        bool gpuOk = false;
        // Offload GPU work to a dedicated thread (avoids blocking caller)
        std::thread gpuThread([&]() {
            if (glInitHeadless() == 0 && glMakeHeadlessCurrent()) {
                GLFormatConverter gpuConverter;
                gpuOk = gpuConverter.convert(src, srcFormat, width, height, dst);
                glMakeHeadlessNotCurrent();
            }
        });
        gpuThread.join();
        if (gpuOk) {
                return IMAGE_ERROR_OK;
            }
            // GPU failed — fall through to CPU
        }
#endif
        if (isYUVFormat(srcFormat) && isRGBFormat(dstFormat))
        {
            if (yuv_to_rgb(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("yuv to rgb transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else if (isYUVFormat(srcFormat) && isYUVFormat(dstFormat))
        {
            if (yuv_to_yuv(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("yuv to yuv transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else if (isRGBFormat(srcFormat) && isYUVFormat(dstFormat))
        {
            if (rgb_to_yuv(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("rgb to yuv transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else if (isRGBFormat(srcFormat) && isRGBFormat(dstFormat))
        {
            if (rgb_to_rgb(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("rgb to rgb transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else if (isRGBFormat(srcFormat) && isRAWFormat(dstFormat))
        {
            if (rgb_to_raw(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("rgb to raw transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else if (isRAWFormat(srcFormat) && isRGBFormat(dstFormat))
        {
            if (raw_to_rgb(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("raw to rgb transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else if (isRAWFormat(srcFormat) && isRAWFormat(dstFormat))
        {
            if (raw_to_raw(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("raw to raw transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else
        {
            LOGE("transfer src format %s to dst format %s not supported",
                mapFormatToString(srcFormat).c_str(), mapFormatToString(dstFormat).c_str());
            return IMAGE_ERROR_UNSUPPORTED_CONVERSION;
        }
        return IMAGE_ERROR_OK;
    }
    int ImScale(int srcW, int srcH, unsigned char* src, int dstW, int dstH, int format, unsigned char* dst)
    {
        NsProcess::ConstImageBufferView srcView{ src, srcW, srcH, format };
        NsProcess::ImageBufferView dstView{ dst, dstW, dstH, format };
        NsProcess::ScaleOptions options;
        options.interpolation = NsProcess::Interpolation::Bicubic;
        options.borderMode = NsProcess::BorderMode::Clamp;
        return NsProcess::ScaleImage(srcView, dstView, options);
    }

    int ImRotate(int srcW, int srcH, unsigned char* src, int dstW, int dstH, int format, int angle, unsigned char* dst)
    {
        NsProcess::ConstImageBufferView srcView{ src, srcW, srcH, format };
        NsProcess::ImageBufferView dstView{ dst, dstW, dstH, format };
        NsProcess::RotateOptions options;
        options.angleDegrees = static_cast<float>(angle);
        options.interpolation = NsProcess::Interpolation::Bilinear;
        options.borderMode = NsProcess::BorderMode::Constant;
        options.fillValue = 0;
        return NsProcess::RotateImage(srcView, dstView, options);
    }

    int ImDenoise(int width, int height, int format, unsigned char* src, unsigned char* dst, int algorithm)
    {
        NsProcess::ConstImageBufferView srcView{ src, width, height, format };
        NsProcess::ImageBufferView dstView{ dst, width, height, format };
        NsProcess::DenoiseOptions options;
        switch (algorithm)
        {
        case 0: // legacy default
        case 1: // legacy average
            options.algorithm = NsProcess::DenoiseAlgorithm::Average;
            break;
        case 2: // legacy median
            options.algorithm = NsProcess::DenoiseAlgorithm::Median;
            break;
        case 3: // legacy gaussian
            options.algorithm = NsProcess::DenoiseAlgorithm::Gaussian;
            break;
        default:
            return -1;
        }
        options.kernelSize = 3;
        options.borderMode = NsProcess::BorderMode::Clamp;
        return NsProcess::DenoiseImage(srcView, dstView, options);
    }

    int ImProbe(std::string path, int& width, int& height,int& channels, int& format, unsigned long& size)
    {
        int ret = -1;
        auto info = imageinfo::parse<imageinfo::FilePathReader>(path);
        width = info.size().width;
        height = info.size().height;
        channels = info.channels();
        size = NsUtils::getFileSize(path);
        int kformat = info.format();
        switch (kformat)
        {
        case imageinfo::kFormatUnknown: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatAvif: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatBmp: { format = IMAGE_FORMAT_BMP; }break;
        case imageinfo::kFormatCur: { format = IMAGE_FORMAT_ICO; }break;
        case imageinfo::kFormatDds: { format = IMAGE_FORMAT_DDS; }break;
        case imageinfo::kFormatGif: { format = IMAGE_FORMAT_GIF; }break;
        case imageinfo::kFormatHdr: { format = IMAGE_FORMAT_HDR; }break;
        case imageinfo::kFormatSvg: { format = IMAGE_FORMAT_SVG; }break;
        case imageinfo::kFormatHeic: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatIcns: { format = IMAGE_FORMAT_ICNS; }break;
        case imageinfo::kFormatIco: { format = IMAGE_FORMAT_ICO; }break;
        case imageinfo::kFormatJ2k: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatJp2: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatJph: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatJpx: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatJpeg: { format = IMAGE_FORMAT_JPEG; }break;
        case imageinfo::kFormatKtx: { format = IMAGE_FORMAT_KTX; }break;
        case imageinfo::kFormatPng: { format = IMAGE_FORMAT_PNG; }break;
        case imageinfo::kFormatPsd: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatQoi: { format = IMAGE_FORMAT_QOI; }break;
        case imageinfo::kFormatTiff: { format = IMAGE_FORMAT_TIFF; }break;
        case imageinfo::kFormatWebp: { format = IMAGE_FORMAT_WEBP; }break;
        case imageinfo::kFormatTga: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatPpm: { format = IMAGE_FORMAT_PPM; }break;
        case imageinfo::kFormatPgm: { format = IMAGE_FORMAT_PGM; }break;
        case imageinfo::kFormatPbm: { format = IMAGE_FORMAT_PBM; }break;
        case imageinfo::kFormatXpm: { format = IMAGE_FORMAT_XPM; }break;
        case imageinfo::kFormatXbm: { format = IMAGE_FORMAT_XBM; }break;
        case imageinfo::kFormatRgba: { format = IMAGE_FORMAT_RGBA;}break;
        case imageinfo::kFormatRgb24: { format = IMAGE_FORMAT_RGB24;}break;
        case imageinfo::kFormatNv12: { format = IMAGE_FORMAT_NV12;}break;
        case imageinfo::kFormatP010: { format = IMAGE_FORMAT_P010;}break;
        case imageinfo::kFormatI420: { format = IMAGE_FORMAT_I420;}break;
        case imageinfo::kFormatYuy2: { format = IMAGE_FORMAT_YUY2;}break;
        case imageinfo::kFormatYuyv: { format = IMAGE_FORMAT_YUY2;}break;
        case imageinfo::kFormatRaw: { format = IMAGE_FORMAT_RAW; }break;
        default:
            break;
        }
        ret = (format != IMAGE_FORMAT_NONE ? 0 : -1);
        return ret;
    }
};