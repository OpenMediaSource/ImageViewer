#include <math.h>
#include <string.h>
#include <assert.h>
#include <vector>
#include "image.h"
#include "imageinfo.h"
#include "imageheif.h"
#include "imagehdr.h"
#include "imageutils.h"
#include "imageio.h"
#include "imagepixel.h"
#include "imagedefines.h"
#include "imagefmttrans.h"
#include "imagecstrans.h"
#include "imageprocess.h"
#include "log.h"
#include "perfstat.h"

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

        Image::ImageBuffer buffer;
        int ret = reader.ReadFrame(0, buffer);
        if (ret != IMAGE_ERROR_OK)
        {
            LOGE("ImRead: failed to decode %s (error %d: %s)",
                 path.c_str(), ret, ImageErrorToString(ret));
            return Mat(0, 0, 0);
        }

        int width = reader.getWidth();
        int height = reader.getHeight();
        int channels = reader.getChannels();
        if (width <= 0 || height <= 0 || channels <= 0 || !buffer.Valid())
        {
            LOGE("ImRead: invalid decode result for %s (%dx%d, %d ch)",
                 path.c_str(), width, height, channels);
            return Mat(0, 0, 0);
        }

        // Gray + alpha (stb_image comp==2, 2-sample TIFF) has no matching
        // Mat format.  Expand to RGBA directly into destination Mat storage.
        if (channels == 2)
        {
            const size_t npix = static_cast<size_t>(width) * static_cast<size_t>(height);
            Mat rgba(width, height, IMAGE_FORMAT_RGBA);
            unsigned char* dst = rgba.Data();
            const unsigned char* src = buffer.data;
            for (size_t i = 0; i < npix; ++i)
            {
                const unsigned char g = src[i * 2 + 0];
                const unsigned char a = src[i * 2 + 1];
                dst[i * 4 + 0] = g;
                dst[i * 4 + 1] = g;
                dst[i * 4 + 2] = g;
                dst[i * 4 + 3] = a;
            }
            return rgba;
        }

        // Adopt the decoder's buffer instead of deep-copying it.  The Mat
        // keeps ImageBuffer::owner alive, so no extra full-frame copy occurs.
        return Mat::Adopt(std::move(buffer));
    }
    Mat ImRead(std::string path, int width, int height, int format)
    {
        unsigned char* data = NULL;
        if (ImRead(path, width, height, format, data) == IMAGE_ERROR_OK)
        {
            return Mat(width, height, format, data);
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
            Image::ImageBuffer buffer;
            int ret = reader.ReadFrame(i, buffer);
            if (ret != IMAGE_ERROR_OK)
            {
                LOGE("ImReadAll: failed to decode frame %d of %s (error %d)",
                     i, path.c_str(), ret);
                continue;
            }

            int width  = reader.getWidth();
            int height = reader.getHeight();
            int channels = reader.getChannels();

            if (channels == 2)
            {
                // Gray + alpha: expand to RGBA so downstream consumers (which
                // assume 1/3/4 channels) never index a 2-channel buffer as 4.
                const size_t npix = static_cast<size_t>(width) * static_cast<size_t>(height);
                Mat rgba(width, height, IMAGE_FORMAT_RGBA);
                unsigned char* dst = rgba.Data();
                const unsigned char* src = buffer.data;
                for (size_t k = 0; k < npix; ++k)
                {
                    const unsigned char g = src[k * 2 + 0];
                    const unsigned char a = src[k * 2 + 1];
                    dst[k * 4 + 0] = g;
                    dst[k * 4 + 1] = g;
                    dst[k * 4 + 2] = g;
                    dst[k * 4 + 3] = a;
                }
                frames.push_back(std::move(rgba));
                continue;
            }

            // Adopt the per-frame owner directly; no memcpy.
            frames.push_back(Mat::Adopt(std::move(buffer)));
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

        // File writers consume tightly packed rows.  ROI views carry the
        // parent's step, so materialise a packed copy once instead of letting
        // the writer read the wrong bytes (or past the ROI).
        if (!image.IsContinuous())
            image = image.Clone();

        // High-bit-depth variants: AVIF can be written at 10/12-bit; HEIC
        // (HEVC) has no bundled encoder, so writing it is rejected. Upper
        // layers use HeifWrite16 directly; here we expand the 8-bit Mat into
        // right-aligned 10/12-bit samples.
        if (format == IMAGE_FORMAT_AVIF_10 || format == IMAGE_FORMAT_AVIF_12)
        {
            if (image.Depth() != CV_8U)
            {
                LOGE("ImWrite: 10/12-bit AVIF direct write needs CV_8U data");
                return IMAGE_ERROR_INVALID_FORMAT;
            }
            if (!ImageIO::ImageWriter::SupportsHighBitDepthWrite())
            {
                LOGE("ImWrite: 10/12-bit AVIF encoder unavailable: %s",
                     HeifWrite16LastError());
                return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
            }

            const int targetBits =
                (format == IMAGE_FORMAT_AVIF_12) ? 12 : 10;
            const int w = image.Cols();
            const int h = image.Rows();
            const int ch = image.Channels();
            if (w <= 0 || h <= 0 || (ch != 1 && ch != 3 && ch != 4))
                return IMAGE_ERROR_INVALID_FORMAT;

            const int outCh = (ch == 4) ? 4 : 3;
            const std::size_t step = image.Step();
            const unsigned char* base = image.Data();
            std::vector<uint16_t> samples(
                static_cast<std::size_t>(w) * h * outCh);
            const uint32_t maxOut = (1u << targetBits) - 1u;
            auto scale8 = [maxOut](unsigned char v) -> uint16_t {
                return static_cast<uint16_t>(
                    (static_cast<uint32_t>(v) * maxOut + 127u) / 255u);
            };

            for (int y = 0; y < h; ++y)
            {
                const unsigned char* row =
                    base + static_cast<std::size_t>(y) * step;
                for (int x = 0; x < w; ++x)
                {
                    const unsigned char* px =
                        row + static_cast<std::size_t>(x) * ch;
                    unsigned char r = 0, g = 0, b = 0, a = 255;
                    if (ch == 1)
                    {
                        r = g = b = px[0];
                    }
                    else
                    {
                        r = px[0];
                        g = px[1];
                        b = px[2];
                        if (ch >= 4) a = px[3];
                    }
                    const std::size_t o =
                        (static_cast<std::size_t>(y) * w + x) * outCh;
                    samples[o + 0] = scale8(r);
                    samples[o + 1] = scale8(g);
                    samples[o + 2] = scale8(b);
                    if (outCh == 4)
                        samples[o + 3] = scale8(a);
                }
            }

            HeifWrite16Options options{};
            options.struct_size = static_cast<int>(sizeof(HeifWrite16Options));
            options.quality = 90;
            options.speed = 6;
            options.threads = 0;
            options.full_chroma = 1;
            options.bit_depth = targetBits;
            options.channels = outCh;
            options.transfer = 1;             // BT.709
            options.color_primaries = 1;      // BT.709
            options.matrix_coefficients = 1;  // BT.709
            options.full_range = 1;

            ImageIO::ImageWriter writer("avif");
            if (!writer.Write16(path, w, h, samples.data(), &options))
            {
                LOGE("ImWrite: %d-bit AVIF write failed", targetBits);
                return IMAGE_ERROR_FILE_WRITE_FAILED;
            }
            return IMAGE_ERROR_OK;
        }
        if (format == IMAGE_FORMAT_HEIF_10 || format == IMAGE_FORMAT_HEIF_12)
        {
            LOGE("ImWrite: 10/12-bit HEIF (HEVC) writing is not supported");
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }

        // The normal-format writers are 8-bit only; writing a float/int Mat
        // would reinterpret its bytes as pixels.
        if ((format == IMAGE_FORMAT_NONE || Format::IsNormalFormat(format)) &&
            image.Depth() != CV_8U)
        {
            LOGE("ImWrite: format %s requires CV_8U data (depth %d)",
                 MapFormatToString(format).c_str(), image.Depth());
            return IMAGE_ERROR_INVALID_FORMAT;
        }

        auto writerDesc = [format]() -> const char*
        {
            switch (format)
            {
            case IMAGE_FORMAT_JPEG: return "jpeg";
            case IMAGE_FORMAT_PPM:  return "ppm";
            case IMAGE_FORMAT_PGM:  return "pgm";
            case IMAGE_FORMAT_PBM:  return "pbm";
            case IMAGE_FORMAT_BMP:  return "bmp";
            case IMAGE_FORMAT_TGA:  return "tga";
            case IMAGE_FORMAT_TIFF: return "tiff";
            case IMAGE_FORMAT_PNG:  return "png";
            case IMAGE_FORMAT_GIF:  return "gif";
            case IMAGE_FORMAT_QOI:  return "qoi";
            case IMAGE_FORMAT_WEBP: return "webp";
            case IMAGE_FORMAT_XBM:  return "xbm";
            case IMAGE_FORMAT_XPM:  return "xpm";
            case IMAGE_FORMAT_AVIF: return "avif";
            default:                return nullptr;
            }
        };

        if (format == IMAGE_FORMAT_NONE)
        {
            ImageIO::ImageWriter writer;
            if (!writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels()))
                return IMAGE_ERROR_FILE_WRITE_FAILED;
            return IMAGE_ERROR_OK;
        }

        const char* desc = writerDesc();
        if (desc != nullptr)
        {
            ImageIO::ImageWriter writer(desc);
            if (!writer.Write(path, image.Data(), image.Cols(), image.Rows(), image.Channels()))
                return IMAGE_ERROR_FILE_WRITE_FAILED;
            return IMAGE_ERROR_OK;
        }

        if (Format::IsNormalFormat(format))
        {
            LOGE("not supported format %s", MapFormatToString(format).c_str());
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }

        int width = image.Cols();
        int height = image.Rows();
        int srcFormat = image.Format();
        unsigned char* pImage = image.Data();
        int requireSize = CalculateImageSize(width, height, srcFormat);
        if (requireSize <= 0)
        {
            LOGE("ImWrite: format %s has no fixed raw size (%dx%d)",
                 Format::MapFormatToString(srcFormat).c_str(), width, height);
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }
        return writeMemToFile(path.c_str(), requireSize, pImage);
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
        case imageinfo::kFormatAvif: { format = IMAGE_FORMAT_AVIF; }break;
        case imageinfo::kFormatBmp: { format = IMAGE_FORMAT_BMP; }break;
        case imageinfo::kFormatCur: { format = IMAGE_FORMAT_ICO; }break;
        case imageinfo::kFormatDds: { format = IMAGE_FORMAT_DDS; }break;
        case imageinfo::kFormatGif: { format = IMAGE_FORMAT_GIF; }break;
        case imageinfo::kFormatHdr: { format = IMAGE_FORMAT_HDR; }break;
        case imageinfo::kFormatSvg: { format = IMAGE_FORMAT_SVG; }break;
        case imageinfo::kFormatHeic: { format = IMAGE_FORMAT_HEIF; }break;
        case imageinfo::kFormatIcns: { format = IMAGE_FORMAT_ICNS; }break;
        case imageinfo::kFormatIco: { format = IMAGE_FORMAT_ICO; }break;
        case imageinfo::kFormatJ2k: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatJp2: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatJph: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatJpx: { format = IMAGE_FORMAT_NONE; }break;
        case imageinfo::kFormatJpeg: { format = IMAGE_FORMAT_JPEG; }break;
        case imageinfo::kFormatKtx: { format = IMAGE_FORMAT_KTX; }break;
        case imageinfo::kFormatPng: { format = IMAGE_FORMAT_PNG; }break;
        case imageinfo::kFormatPsd: { format = IMAGE_FORMAT_PSD; }break;
        case imageinfo::kFormatQoi: { format = IMAGE_FORMAT_QOI; }break;
        case imageinfo::kFormatTiff: { format = IMAGE_FORMAT_TIFF; }break;
        case imageinfo::kFormatWebp: { format = IMAGE_FORMAT_WEBP; }break;
        case imageinfo::kFormatTga: { format = IMAGE_FORMAT_TGA; }break;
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

        // Promote HEIF/AVIF to their explicit 10/12-bit variants so callers can
        // pick the high-bit-depth path without a separate capability flag.
        if (format == IMAGE_FORMAT_HEIF || format == IMAGE_FORMAT_AVIF)
        {
            // imageinfo parses pixi/av1C/hvcC from the header; fall back to
            // libheif only when the container does not expose the depth.
            int bits = static_cast<int>(info.GetBitDepth());
            if (bits <= 0)
                bits = HeifProbeBitDepth(path.c_str());
            if (format == IMAGE_FORMAT_HEIF)
            {
                if (bits >= 12) format = IMAGE_FORMAT_HEIF_12;
                else if (bits >= 10) format = IMAGE_FORMAT_HEIF_10;
            }
            else
            {
                if (bits >= 12) format = IMAGE_FORMAT_AVIF_12;
                else if (bits >= 10) format = IMAGE_FORMAT_AVIF_10;
            }
        }
        ret = (format != IMAGE_FORMAT_NONE ? 0 : -1);
        return ret;
    }

    int ImHdr2Sdr(const ImageBuffer& src, const ImageColorInfo& color,
                  ImageBuffer& dst, const ImageHdr::ToneMapOptions& options)
    {
        if (!src.Valid() || src.bitDepth <= 8)
            return IMAGE_ERROR_INVALID_FORMAT;
        if (src.channels != 3 && src.channels != 4)
            return IMAGE_ERROR_INVALID_FORMAT;

        ImageHdr::TransferFunction transfer;
        switch (color.transferCode)
        {
        case 16: transfer = ImageHdr::TRANSFER_PQ;  break;  // NCLX PQ
        case 18: transfer = ImageHdr::TRANSFER_HLG; break;  // NCLX HLG
        default: return IMAGE_ERROR_INVALID_FORMAT;
        }

        const int dstChannels = (src.channels == 4) ? 4 : 3;
        if (!dst.Valid())
        {
            dst = ImageBuffer::Alloc(
                src.width, src.height, dstChannels, 0, false, 8);
            if (!dst.Valid())
                return IMAGE_ERROR_OUT_OF_MEMORY;
        }
        else if (dst.width != src.width || dst.height != src.height ||
                 dst.channels != dstChannels || dst.bitDepth != 8)
        {
            return IMAGE_ERROR_INVALID_SIZE;
        }

        const int srcStride = src.stride
            ? static_cast<int>(src.stride)
            : static_cast<int>(src.RowBytes());
        return ImageHdr::ToneMapHdr2Sdr(
            src.Data16(), src.width, src.height, src.channels, srcStride,
            src.bitDepth, color.bt2020Primaries, transfer, options,
            dst.data, dstChannels);
    }

    int ImHdr2Sdr(const ImageBuffer& src, const ImageColorInfo& color,
                  ImageBuffer& dst)
    {
        ImageHdr::ToneMapOptions options = ImageHdr::ResolveToneMapOptions();
        if (color.sourcePeakNits > 0.0f)
            options.sourcePeakNits = color.sourcePeakNits;
        return ImHdr2Sdr(src, color, dst, options);
    }

    int ImSdr2Hdr(const ImageBuffer& src, ImageBuffer& dst,
                  ImageColorInfo* dstColor,
                  const ImageHdr::Sdr2HdrOptions& options)
    {
        if (!src.Valid() || src.bitDepth > 8)
            return IMAGE_ERROR_INVALID_FORMAT;
        if (src.channels != 1 && src.channels != 3 && src.channels != 4)
            return IMAGE_ERROR_INVALID_FORMAT;

        if (!dst.Valid())
        {
            dst = ImageBuffer::Alloc(src.width, src.height, 3, 0, false, 10);
            if (!dst.Valid())
                return IMAGE_ERROR_OUT_OF_MEMORY;
        }
        else if (dst.width != src.width || dst.height != src.height ||
                 dst.channels != 3 || dst.bitDepth != 10)
        {
            return IMAGE_ERROR_INVALID_SIZE;
        }

        const int srcStride = src.stride
            ? static_cast<int>(src.stride)
            : static_cast<int>(src.RowBytes());
        const int ret = ImageHdr::ConvertSdr2Hdr(
            src.data, src.width, src.height, src.channels,
            srcStride, options, dst.data);
        if (ret != IMAGE_ERROR_OK)
            return ret;

        if (dstColor)
        {
            *dstColor = ImageColorInfo();
            dstColor->transferCode = 16;        // PQ
            dstColor->colorPrimaries = 9;       // BT.2020
            dstColor->matrixCoefficients = 9;   // BT.2020 non-constant
            dstColor->fullRange = true;
            dstColor->bt2020Primaries = true;
            dstColor->sourcePeakNits = options.peakNits;
            dstColor->maxContentLightLevel =
                static_cast<unsigned>(options.peakNits + 0.5f);
            dstColor->maxPicAverageLightLevel =
                static_cast<unsigned>(options.peakNits + 0.5f);
        }
        return IMAGE_ERROR_OK;
    }

    int ImSdr2Hdr(const ImageBuffer& src, ImageBuffer& dst,
                  ImageColorInfo* dstColor)
    {
        return ImSdr2Hdr(src, dst, dstColor,
                         ImageHdr::MakeDefaultSdr2HdrOptions());
    }

    int ImWatermark(const ImageBuffer& src, ImageBuffer& dst,
                    const ImageProcess::WatermarkOptions& options)
    {
        if (!src.data)
            return IMAGE_ERROR_NULL_POINTER;
        if (src.width <= 0 || src.height <= 0)
            return IMAGE_ERROR_EMPTY_IMAGE;
        if (!src.Valid())
            return IMAGE_ERROR_INVALID_SIZE;
        if (src.bitDepth != 8)
            return IMAGE_ERROR_INVALID_FORMAT;
        if (src.channels != 3 && src.channels != 4)
            return IMAGE_ERROR_INVALID_FORMAT;

        if (!dst.data)
        {
            dst = ImageBuffer::Alloc(src.width, src.height, src.channels);
            if (!dst.Valid())
                return IMAGE_ERROR_OUT_OF_MEMORY;
        }
        else if (!dst.Valid() ||
                 dst.width != src.width || dst.height != src.height ||
                 dst.channels != src.channels || dst.bitDepth != 8)
        {
            return IMAGE_ERROR_INVALID_SIZE;
        }

        const int format = (src.channels == 3)
            ? IMAGE_FORMAT_RGB24 : IMAGE_FORMAT_RGBA;
        const std::size_t srcRowBytes = src.RowBytes();
        const std::size_t dstRowBytes = dst.RowBytes();
        const bool srcTight = src.stride == 0 || src.stride == srcRowBytes;
        const bool dstTight = dst.stride == 0 || dst.stride == dstRowBytes;

        ImageBuffer tightSrc;
        const ImageBuffer* srcBuffer = &src;
        if (!srcTight)
        {
            tightSrc = ImageBuffer::Alloc(src.width, src.height,
                src.channels);
            if (!tightSrc.Valid())
                return IMAGE_ERROR_OUT_OF_MEMORY;
            for (int y = 0; y < src.height; ++y)
            {
                std::memcpy(tightSrc.Row(y), src.Row(y), srcRowBytes);
            }
            srcBuffer = &tightSrc;
        }

        ImageBuffer tightDst;
        ImageBuffer* dstBuffer = &dst;
        if (!dstTight)
        {
            tightDst = ImageBuffer::Alloc(dst.width, dst.height,
                dst.channels);
            if (!tightDst.Valid())
                return IMAGE_ERROR_OUT_OF_MEMORY;
            dstBuffer = &tightDst;
        }

        ImageProcess::ImageBufferView srcView;
        srcView.data = srcBuffer->data;
        srcView.width = srcBuffer->width;
        srcView.height = srcBuffer->height;
        srcView.format = format;

        ImageProcess::ImageBufferView dstView;
        dstView.data = dstBuffer->data;
        dstView.width = dstBuffer->width;
        dstView.height = dstBuffer->height;
        dstView.format = format;

        if (ImageProcess::WatermarkImage(srcView, dstView, options) != 0)
            return IMAGE_ERROR_INVALID_SIZE;

        if (!dstTight)
        {
            for (int y = 0; y < dst.height; ++y)
            {
                std::memcpy(dst.Row(y), tightDst.Row(y), dstRowBytes);
            }
        }
        return IMAGE_ERROR_OK;
    }

    int ImWatermark(ImageBuffer& image,
                    const ImageProcess::WatermarkOptions& options)
    {
        return ImWatermark(image, image, options);
    }
};