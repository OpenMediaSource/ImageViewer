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
#include "imageprocess.h"
#include "log.h"
#include "perfstat.h"

// GPU-accelerated format conversion (requires OpenGL context)
#include "glformattrans.h"
#include "gldenoise.h"
#include "glscale.h"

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

namespace Image
{
    using namespace Format;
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
        int requireSize = CalculateImageSize(width, height, format);
        if (requireSize <= 0)
        {
            // File formats (PNG/JPEG/XBM/..., bits==-1 in formatStringMap)
            // have no fixed raw pixel size 鈥?this overload only accepts raw
            // pixel formats (YUV/RGB/RAW/BAYER).  Error out instead of
            // asserting: batch/tools callers probe file formats too.
            LOGE("ImRead: format %s has no fixed raw size (%dx%d)",
                 Format::MapFormatToString(format).c_str(), width, height);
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

        // Transfer ownership on success 鈥?the caller gets a raw pointer while
        // im_shared_buf guarantees lifetime until the next ImRead or exit.
        if (internalAlloc)
            im_shared_buf = std::shared_ptr<unsigned char>(image, free);
        return IMAGE_ERROR_OK;
    }
    Mat ImRead(std::string path)
    {
        ImageIO::ImageReader reader;
        if (!reader.Load(path))
        {
            LOGE("ImRead: failed to load header for %s", path.c_str());
            return Mat(0, 0, 0);
        }

        unsigned char* data = NULL;
        int ret = reader.ReadFrame(data);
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
        // Mat format.  Wrapping it as RGBA would make Clone() read 4 B/px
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
            return view.Clone();
        }

        int format = (channels == 3 ? IMAGE_FORMAT_RGB24 : IMAGE_FORMAT_RGBA);
        format = (channels == 1 ? IMAGE_FORMAT_Y8 : format);
        // Own the pixels: wrap the reader-owned buffer as a non-owning view,
        // then deep-copy into a self-contained Mat.  Without the clone the
        // returned Mat would dangle as soon as the reader dies (TIFF/GIF
        // session buffers) or the next stb decode replaces the shared buffer.
        Mat view(width, height, format, data);
        return view.Clone();
    }
    Mat ImRead(std::string path, int width, int height, int format)
    {
        unsigned char* data = NULL;
        if (ImRead(path, width, height, format, data) == IMAGE_ERROR_OK)
        {
            Mat view(width, height, format, data);
            return view.Clone();
        }
        return Mat(0, 0, 0);
    }
    std::vector<Mat> ImReadAll(std::string path)
    {
        std::vector<Mat> frames;
        ImageIO::ImageReader reader;
        if (!reader.Load(path))
        {
            LOGE("ImReadAll: failed to load header for %s", path.c_str());
            return frames;
        }

        int count = reader.GetFrameCount();
        for (int i = 0; i < count; ++i)
        {
            unsigned char* data = NULL;
            int ret = reader.ReadFrame(i, data);
            if (ret != IMAGE_ERROR_OK)
            {
                LOGE("ImReadAll: failed to decode frame %d of %s (error %d)",
                     i, path.c_str(), ret);
                continue;
            }

            int width  = reader.getWidth();
            int height = reader.getHeight();
            int channels = reader.getChannels();

            // Deep-copy: data from ReadFrame is owned by reader (freed when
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
                frames.push_back(view.Clone());
                continue;
            }

            size_t dataSize = static_cast<size_t>(width) * height * channels;
            Mat frame(width, height, channels);
            memcpy(frame.Data(), data, dataSize);
            frames.push_back(std::move(frame));
        }
        return frames;
    }

    int ImWrite(std::string path, int width, int height,int format, unsigned char* image)
    {
        // Raw dump write: only raw pixel formats (YUV/RGB packed/RAW/BAYER)
        // have a fixed size.  File formats (and NONE) are rejected with an
        // error instead of asserting.
        if (format == IMAGE_FORMAT_NONE || Format::IsNormalFormat(format))
        {
            LOGE("unsupported format %s for raw write", Format::MapFormatToString(format).c_str());
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }
        int requireSize = CalculateImageSize(width, height, format);
        if (requireSize <= 0)
        {
            LOGE("ImWrite: format %s has no fixed raw size (%dx%d)",
                 Format::MapFormatToString(format).c_str(), width, height);
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }
        return writeMemToFile(path.c_str(), requireSize, image);
    }
    int ImWrite(std::string path, Mat image, int format = IMAGE_FORMAT_NONE)
    {
        // Guard BEFORE touching Data(): an empty Mat (failed/pending load)
        // used to abort here via Mat::Data()'s assert(!Empty()).
        if (image.Empty())
        {
            LOGE("ImWrite: empty image for %s", path.c_str());
            return IMAGE_ERROR_EMPTY_IMAGE;
        }
        unsigned char* data = image.Data();
        if (format == IMAGE_FORMAT_NONE)
        {
            ImageIO::ImageWriter writer;
            writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels());
        }
        else if (format == IMAGE_FORMAT_JPEG)
        {
            ImageIO::ImageWriter writer("jpeg");
            writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels());
        }
        else if (format == IMAGE_FORMAT_PPM )
        {
            ImageIO::ImageWriter writer("ppm");
            writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels());
        }
        else if (format == IMAGE_FORMAT_PGM )
        {
            ImageIO::ImageWriter writer("pgm");
            writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels());
        }
        else if (format == IMAGE_FORMAT_PBM )
        {
            ImageIO::ImageWriter writer("pbm");
            writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels());
        }
        else if (format == IMAGE_FORMAT_BMP )
        {
            ImageIO::ImageWriter writer("bmp");
            writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels());
        }
        else if (format == IMAGE_FORMAT_TIFF )
        {
            ImageIO::ImageWriter writer("tiff");
            writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels());
        }
        else if (format == IMAGE_FORMAT_PNG )
        {
            ImageIO::ImageWriter writer("png");
            writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels());
        }
        else if (format == IMAGE_FORMAT_GIF )
        {
            ImageIO::ImageWriter writer("gif");
            writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels());
        }
        else if (format == IMAGE_FORMAT_WEBP )
        {
            ImageIO::ImageWriter writer("webp");
            if (!writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels()))
                return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
        else if (format == IMAGE_FORMAT_XBM)
        {
            ImageIO::ImageWriter writer("xbm");
            if (!writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels()))
                return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
        else if (format == IMAGE_FORMAT_XPM)
        {
            ImageIO::ImageWriter writer("xpm");
            if (!writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels()))
                return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
        else if (format == IMAGE_FORMAT_HEIF)
        {
            ImageIO::ImageWriter writer("heif");
            if (!writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels()))
                return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
        else if (format == IMAGE_FORMAT_AVIF)
        {
            ImageIO::ImageWriter writer("avif");
            if (!writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels()))
                return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
        else if (!Format::IsNormalFormat(format))
        {
            int width = image.Cols();
            int height = image.Rows();
            int format = image.Format();
            unsigned char* pImage = image.Data();
            int requireSize = CalculateImageSize(width, height, format);
            if (requireSize <= 0)
            {
                LOGE("ImWrite: format %s has no fixed raw size (%dx%d)",
                     Format::MapFormatToString(format).c_str(), width, height);
                return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
            }
            return writeMemToFile(path.c_str(), requireSize, pImage);
        }
        else
        {
            LOGE("not supported format %s", MapFormatToString(format).c_str());
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }
        return 0;
    }
    Mat ImCopy(Mat image)
    {
        return image.Clone();
    }
    Mat ImClip(Mat image, Rect rect)
    {
        Mat img(image, rect.x, rect.x + rect.w, rect.y, rect.y + rect.h);
        return img;
    }
    Mat ImFlip(Mat image)
    {
        if (image.Empty())
            return Mat();
        Mat result = image.Clone();
        int rows = result.Rows();
        int cols = result.Cols();
        int channels = result.Channels();
        for (int i = 0; i < rows / 2; i++)
        {
            for (int j = 0; j < cols; j++)
            {
                for (int c = 0; c < channels; c++)
                {
                    unsigned char temp = result.At<unsigned char>(i, j, c);
                    result.At<unsigned char>(i, j, c) = result.At<unsigned char>(rows - 1 - i, j, c);
                    result.At<unsigned char>(rows - 1 - i, j, c) = temp;
                }
            }
        }
        return result;
    }
    int ImSplit(Mat image, Mat& out, int channelIndex)
    {
        int width = image.Rows();
        int height = image.Cols();
        int chan = image.Channels();
        for (int i = 0; i < width; i++)
            for (int j = 0; j < height; j++)
                out.At<unsigned char>(i, j) = image.At<unsigned char>(i, j, channelIndex);
        return 0;
    }
    Mat ImMerge(Mat src, Mat dst)
    {
        int width = dst.Rows();
        int height = dst.Cols();
        int chan = dst.Channels();
        Mat img = dst.Clone();
        for (int i = 0; i < width; i++)
            for (int j = 0; j < height; j++)
                for (int k = 0; k < chan; k++)
                {
                    int dstVal = dst.At<unsigned char>(i, j, k);
                    int srcVal = src.At<unsigned char>(i, j, k);
                    int val = (srcVal + dstVal) / 2;
                    dst.At<unsigned char>(i, j, k) = val;
                }
        return img;
    }
    Mat ImShrink(Mat image, int borderSize)
    {
        Mat img;
        return img;
    }
    Mat ImExpand(Mat image, int borderSize)
    {
        Mat img;
        return img;
    }
    int ImConvertColorSpace(Mat src, Mat dst, MatCsTransFlags flags)
    {
        switch (flags)
        {
        case CV_TRANS_UNKNOWN:
            /* code */
            break;
        case CV_TRANS_RGB_TO_XYZ:
        {
            assert(src.Format() == IMAGE_FORMAT_RGB24 || src.Format() == IMAGE_FORMAT_RGBA);
            assert(src.Channels() == dst.Channels());
            assert(dst.Depth() == CV_32F);
            RGBToXYZConverter converter;
            for (int i = 0; i < src.Rows(); i++)
                for (int j = 0; j < src.Cols(); j++)
                {
                    unsigned char r = src.At<unsigned char>(i, j, 0);
                    unsigned char g = src.At<unsigned char>(i, j, 1);
                    unsigned char b = src.At<unsigned char>(i, j, 2);
                    Eigen::Vector3d rgb(r, g, b);
                    Eigen::Vector3d xyz = converter.RGBToXYZ(rgb);
                    dst.At<float>(i, j, 0) = (float)xyz.x();
                    dst.At<float>(i, j, 1) = (float)xyz.y();
                    dst.At<float>(i, j, 2) = (float)xyz.z();
                }
        }
        /* code */
        break;
        case CV_TRANS_XYZ_TO_RGB:
        {
            assert(src.Format() == IMAGE_FORMAT_RGB24 || src.Format() == IMAGE_FORMAT_RGBA);
            assert(src.Channels() == dst.Channels());
            assert(src.Depth() == CV_32F);
            RGBToXYZConverter converter;
            for (int i = 0; i < src.Rows(); i++)
                for (int j = 0; j < src.Cols(); j++)
                {
                    float x = src.At<float>(i, j, 0);
                    float y = src.At<float>(i, j, 1);
                    float z = src.At<float>(i, j, 2);
                    Eigen::Vector3d xyz(x, y, z);
                    Eigen::Vector3d rgb = converter.XYZToRGB(xyz);
                    dst.At<unsigned char>(i, j, 0) = 255 * rgb.x();
                    dst.At<unsigned char>(i, j, 1) = 255 * rgb.y();
                    dst.At<unsigned char>(i, j, 2) = 255 * rgb.z();
                }
        }
        break;
        default:
            break;
        }
        return 0;
    }
    int ImConvertFormat(int width, int height, int srcFormat, unsigned char* src, int dstFormat, unsigned char* dst)
    {
        ImageUtils::ScopedTimer total("convert.total");
#if 1
        // GPU-accelerated path: images > 1080p, RGBA/RGB24 output, GL context available
        static constexpr long long k1080pThreshold = 1920LL * 1080;
        if ((dstFormat == IMAGE_FORMAT_RGBA || dstFormat == IMAGE_FORMAT_RGB24) &&
            static_cast<long long>(width) * height > k1080pThreshold)
        {
            ImageUtils::ScopedTimer gpu("convert.gpu");
            const bool gpuOk = (dstFormat == IMAGE_FORMAT_RGBA)
                ? (ImageGL::GlFormatConvert(src, srcFormat, width, height, dst) == 0)
                : (ImageGL::GlFormatConvertToRgb24(src, srcFormat, width, height, dst) == 0);
            if (gpuOk) {
                LOGI("using gpu to convert format tranfer ops");
                return IMAGE_ERROR_OK;
            }
            // GPU failed - fall through to CPU
        }
#endif
        ImageUtils::ScopedTimer cpu("convert.cpu");
        LOGI("using cpu to convert format tranfer ops");
        if (IsYUVFormat(srcFormat) && IsRGBFormat(dstFormat))
        {
            if (YUVToRGB(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("yuv to rgb transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else if (IsYUVFormat(srcFormat) && IsYUVFormat(dstFormat))
        {
            if (YUVToYUV(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("yuv to yuv transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else if (IsRGBFormat(srcFormat) && IsYUVFormat(dstFormat))
        {
            if (RGBToYUV(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("rgb to yuv transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else if (IsRGBFormat(srcFormat) && IsRGBFormat(dstFormat))
        {
            if (RGBToRGB(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("rgb to rgb transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else if (IsRGBFormat(srcFormat) && IsRAWFormat(dstFormat))
        {
            if (RGBToRaw(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("rgb to raw transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else if (IsRAWFormat(srcFormat) && IsRGBFormat(dstFormat))
        {
            if (RawToRGB(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("raw to rgb transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else if (IsRAWFormat(srcFormat) && IsRAWFormat(dstFormat))
        {
            if (RawToRaw(src, srcFormat, dst, dstFormat, width, height))
            {
                LOGE("raw to raw transfer failed");
                return IMAGE_ERROR_CONVERSION_FAILED;
            }
        }
        else
        {
            LOGE("transfer src format %s to dst format %s not supported",
                MapFormatToString(srcFormat).c_str(), MapFormatToString(dstFormat).c_str());
            return IMAGE_ERROR_UNSUPPORTED_CONVERSION;
        }
        return IMAGE_ERROR_OK;
    }
    int ImScale(int srcW, int srcH, unsigned char* src, int dstW, int dstH, int format, unsigned char* dst)
    {
        ImageUtils::ScopedTimer total("scale.total");
        if (format == IMAGE_FORMAT_RGBA)
        {
            ImageUtils::ScopedTimer gpu("scale.gpu");
            if (ImageGL::GlScale(src, srcW, srcH, dst, dstW, dstH) == 0)
            {
                return IMAGE_ERROR_OK;
            }
            // GPU failed - fall through to CPU
        }

        ImageUtils::ScopedTimer cpu("scale.cpu");
        ImageProcess::ImageBufferView srcView{ src, srcW, srcH, format };
        ImageProcess::ImageBufferView dstView{ dst, dstW, dstH, format };
        ImageProcess::ScaleOptions options;
        options.interpolation = ImageProcess::Interpolation::Bicubic;
        options.borderMode = ImageProcess::BorderMode::Clamp;
        return ImageProcess::ScaleImage(srcView, dstView, options);
    }

    int ImRotate(int srcW, int srcH, unsigned char* src, int dstW, int dstH, int format, int angle, unsigned char* dst)
    {
        ImageProcess::ImageBufferView srcView{ src, srcW, srcH, format };
        ImageProcess::ImageBufferView dstView{ dst, dstW, dstH, format };
        ImageProcess::RotateOptions options;
        options.angleDegrees = static_cast<float>(angle);
        options.interpolation = ImageProcess::Interpolation::Bilinear;
        options.borderMode = ImageProcess::BorderMode::Constant;
        options.fillValue = 0;
        ImageUtils::ScopedTimer total("rotate.total");
        return ImageProcess::RotateImage(srcView, dstView, options);
    }

    int ImDenoise(int width, int height, int format, unsigned char* src, unsigned char* dst, int algorithm)
    {
        ImageProcess::DenoiseOptions options;
        switch (algorithm)
        {
        case 0: // legacy default
        case 1: // legacy average
            options.algorithm = ImageProcess::DenoiseAlgorithm::Average;
            break;
        case 2: // legacy median
            options.algorithm = ImageProcess::DenoiseAlgorithm::Median;
            break;
        case 3: // legacy gaussian
            options.algorithm = ImageProcess::DenoiseAlgorithm::Gaussian;
            break;
        default:
            return -1;
        }
        options.kernelSize = 3;
        options.borderMode = ImageProcess::BorderMode::Clamp;

#if 1
        // GPU-accelerated path: images > 1080p, RGBA input, GL context
        // available. Mirrors ImScale's GPU-first pattern with the 1080p
        // threshold of ImConvertFormat; any GPU failure falls back to the
        // CPU filter below. The Anime4K bilateral filters have no Gaussian
        // equivalent, so legacy gaussian stays CPU-only.
        static constexpr long long k1080pThreshold = 1920LL * 1080;
        ImageGL::GlDenoiseMode gpuMode = ImageGL::GL_DENOISE_OFF;
        if (format == IMAGE_FORMAT_RGBA &&
            static_cast<long long>(width) * height > k1080pThreshold)
        {
            if (options.algorithm == ImageProcess::DenoiseAlgorithm::Average)
                gpuMode = ImageGL::GL_DENOISE_BILATERAL_MEAN;
            else if (options.algorithm == ImageProcess::DenoiseAlgorithm::Median)
                gpuMode = ImageGL::GL_DENOISE_BILATERAL_MEDIAN;
        }
        if (gpuMode != ImageGL::GL_DENOISE_OFF)
        {
            ImageUtils::ScopedTimer gpu("denoise.gpu");
            ImageGL::GlDenoiseConfig config{};
            config.struct_size = static_cast<int>(sizeof(config));
            config.enabled = 1;
            config.mode = gpuMode;
            config.backend = ImageGL::GL_GPU_BACKEND_AUTO;
            if (ImageGL::GlDenoiseConfigure(&config) == 0 &&
                ImageGL::GlDenoise(src, width, height, dst) == 0)
            {
                LOGI("using gpu to denoise ops");
                return IMAGE_ERROR_OK;
            }
            LOGI("gpu denoise failed (%s), falling back to cpu",
                ImageGL::GlDenoiseLastError());
            // GPU failed - fall through to CPU
        }
#endif
        ImageUtils::ScopedTimer cpu("denoise.cpu");
        LOGI("using cpu to denoise ops");
        ImageProcess::ImageBufferView srcView{ src, width, height, format };
        ImageProcess::ImageBufferView dstView{ dst, width, height, format };
        return ImageProcess::DenoiseImage(srcView, dstView, options);
    }

    int ImProbe(std::string path, int& width, int& height,int& channels, int& format, unsigned long& size)
    {
        int ret = -1;
        auto info = imageinfo::Parse<imageinfo::FilePathReader>(path,
            imageinfo::GuessFormatFromFileExtension(path));
        width = info.GetSize().width;
        height = info.GetSize().height;
        channels = info.Channels();
        size = ImageUtils::GetFileSize(path);
        int kformat = info.GetFormat();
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