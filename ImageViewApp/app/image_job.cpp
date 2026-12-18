// Image jobs. No ImGui / OpenGL code belongs in this file.
//
// The synchronous read/convert/write core is shared by the viewer loader, the
// per-image "Image Trans" action and both batch modes. The batch workers only
// touch job state under BatchProgress::resultMutex.
//
// Batch processing is CPU-only: the shared conversion core is CPU-only and
// scaling remains a CPU pipeline.

#include "image_job.h"

#include "scale_job.h"

#include "app.h"
#include "i18n.h"
#include "job_utils.h"

#include "imagedefines.h"
#include "imagebuffer.h"
#include "imageheif.h"
#include "imageio.h"
#include "imagepixel.h"
#include "imageplugin_client.h"
#include "plugin_format.h"
#include "imageprocess.h"
#include "log.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <exception>
#include <fstream>
#include <memory>
#include <mutex>
#include <vector>

namespace Application
{
    // ========================================================================
    // Shared per-file conversion core
    // ========================================================================
    static std::mutex g_imageReadMutex;

    Image::Mat ReadSourceImage(const std::string& path,
        int inFormat, int width, int height, unsigned long expectedFileSize,
        int& errorCode, std::string& errorMessage, bool allowProbeFallback)
    {
        // Serializes the library's function-static decode buffers (XbmRead,
        // QoiRead, raw ImRead) across the open worker threads and the batch
        // conversion thread.
        std::lock_guard<std::mutex> lock(g_imageReadMutex);
        Image::Mat img;

        if (Format::IsNormalFormat(inFormat))
        {
            img = Image::ImRead(path);
        }
        else if (Format::IsYUVFormat(inFormat) ||
            Format::IsRGBFormat(inFormat) ||
            Format::IsRAWFormat(inFormat) ||
            Format::IsGRAYFormat(inFormat))
        {
            unsigned int srcSize = Format::CalculateImageSize(width, height, inFormat);
            if (expectedFileSize != 0 &&
                (srcSize == 0 || expectedFileSize != (unsigned long)srcSize))
            {
                errorCode = IMAGE_ERROR_INVALID_SIZE;
                errorMessage = _T("File size mismatch with expected image dimensions");
                return Image::Mat();
            }
            img = Image::ImRead(path, width, height, inFormat);
        }

        if (img.Empty() && allowProbeFallback)
        {
            // Probe fallback — only raw pixel formats have a fixed raw size;
            // re-reading file formats (PNG/JPEG/XBM/HDR/SVG, ...) through the
            // raw overload is meaningless and the raw ImRead rejects them.
            int w = 0, h = 0, ch = 0, fmt = 0;
            unsigned long fsize = 0;
            if (Image::ImProbe(path, w, h, ch, fmt, fsize) == 0 &&
                !Format::IsNormalFormat(fmt))
            {
                errorCode = IMAGE_ERROR_OK;
                errorMessage.clear();
                img = Image::ImRead(path, w, h, fmt);
            }
        }

        if (img.Empty() && errorCode == IMAGE_ERROR_OK)
        {
            errorCode = IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
            errorMessage = _T("Failed to read source image");
        }
        return img;
    }

    Image::Mat ReadNativeFrame(const std::string& path, int format,
        int width, int height, int frameIndex,
        int& errorCode, std::string& errorMessage)
    {
        // Native multi-frame dumps are plain concatenated pixel buffers, so a
        // frame is a fixed-size byte range. Serialize with the other raw
        // readers for consistency with ReadSourceImage.
        std::lock_guard<std::mutex> lock(g_imageReadMutex);

        if (width <= 0 || height <= 0 || frameIndex < 0)
        {
            errorCode = IMAGE_ERROR_INVALID_SIZE;
            errorMessage = _T("Invalid native frame request");
            return Image::Mat();
        }

        const unsigned int frameBytes = Format::CalculateImageSize(
            static_cast<unsigned int>(width), static_cast<unsigned int>(height),
            format);
        if (frameBytes == 0)
        {
            errorCode = IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
            errorMessage = _T("Unsupported native format size");
            return Image::Mat();
        }

        const std::uint64_t offset =
            static_cast<std::uint64_t>(frameIndex) * frameBytes;

        std::ifstream in(path, std::ios::binary);
        if (!in)
        {
            errorCode = IMAGE_ERROR_FILE_OPEN_FAILED;
            errorMessage = ImageErrorToString(errorCode);
            return Image::Mat();
        }
        in.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
        if (!in)
        {
            errorCode = IMAGE_ERROR_FILE_READ_FAILED;
            errorMessage = _T("Frame offset is outside the file");
            return Image::Mat();
        }

        std::vector<unsigned char> buffer(frameBytes);
        in.read(reinterpret_cast<char*>(buffer.data()),
            static_cast<std::streamsize>(frameBytes));
        if (in.gcount() != static_cast<std::streamsize>(frameBytes))
        {
            errorCode = IMAGE_ERROR_FILE_READ_FAILED;
            errorMessage = _T("Truncated native frame");
            return Image::Mat();
        }

        try
        {
            return Image::Mat(width, height, format, buffer.data());
        }
        catch (const std::exception& e)
        {
            errorCode = IMAGE_ERROR_OUT_OF_MEMORY;
            errorMessage = e.what();
            return Image::Mat();
        }
    }

    // ImConvertFormat has no grayscale<->RGB branch, so expanding Y8/Y800/Y16
    // to RGBA keeps grayscale raw inputs usable for normal-format output
    // (PNG/JPEG/...).
    static void ExpandGrayToRgba(Image::Mat& src, Image::Mat& dst)
    {
        const int width = src.Cols();
        const int height = src.Rows();
        Pixel::PixPos pos;
        Pixel::PixValue value;
        for (int y = 0; y < height; ++y)
        {
            pos.y = static_cast<unsigned int>(y);
            for (int x = 0; x < width; ++x)
            {
                pos.x = static_cast<unsigned int>(x);
                Pixel::GetPixValueByFormat(src.Data(), width, height, value,
                    pos, src.Format());
                Pixel::SetPixValueByFormat(dst.Data(), width, height, value,
                    pos, dst.Format());
            }
        }
    }

    Image::Mat ConvertImageMat(Image::Mat& src, int dstFormat,
        int& errorCode, std::string& errorMessage)
    {
        if (src.Empty())
        {
            errorCode = IMAGE_ERROR_NULL_POINTER;
            errorMessage = _T("Empty source image");
            return Image::Mat();
        }
        if (src.Format() == dstFormat)
        {
            return src;
        }
        if ((Format::IsYUVFormat(dstFormat) || Format::IsRGBFormat(dstFormat) ||
            Format::IsRAWFormat(dstFormat)) &&
            Format::CalculateImageSize(src.Cols(), src.Rows(), dstFormat) == 0)
        {
            errorCode = IMAGE_ERROR_INVALID_SIZE;
            errorMessage = _T("Unsupported target format size");
            return Image::Mat();
        }

        int convertFormat = Format::IsNormalFormat(dstFormat)
            ? Format::IMAGE_FORMAT_RGBA : dstFormat;
        // Must use the ImgFormat overload: passing the int format constant to
        // Mat(cols, rows, channels, depth) would set channels_ to the raw enum
        // value (e.g. 67 for RGBA) and format_ to NONE.
        Image::Mat dst(src.Cols(), src.Rows(),
            static_cast<Format::ImgFormat>(convertFormat));
        int ret = Image::ImConvertFormat(src.Cols(), src.Rows(), src.Format(),
            src.Data(), convertFormat, dst.Data());
        if (ret != 0 && Format::IsGRAYFormat(src.Format()) &&
            convertFormat == Format::IMAGE_FORMAT_RGBA)
        {
            ExpandGrayToRgba(src, dst);
            ret = IMAGE_ERROR_OK;
        }
        if (ret != 0)
        {
            errorCode = ret;
            errorMessage = ImageErrorToString(ret);
            return Image::Mat();
        }
        return dst;
    }

    bool ConvertImageMatInto(Image::Mat& src, Image::Mat& dst, int dstFormat,
        int& errorCode, std::string& errorMessage)
    {
        if (src.Empty() || dst.Empty())
        {
            errorCode = IMAGE_ERROR_NULL_POINTER;
            errorMessage = _T("Empty source image");
            return false;
        }
        if (dst.Cols() != src.Cols() || dst.Rows() != src.Rows())
        {
            errorCode = IMAGE_ERROR_INVALID_SIZE;
            errorMessage = _T("Target buffer size mismatch");
            return false;
        }

        const int convertFormat = Format::IsNormalFormat(dstFormat)
            ? Format::IMAGE_FORMAT_RGBA : dstFormat;
        if (src.Format() == convertFormat)
        {
            // src already matches: copy rows into the supplied storage. Kept
            // simple (row memcpy) because this path is only used for the small
            // source image on its way into the plugin.
            const size_t rowBytes = static_cast<size_t>(src.Step());
            if (rowBytes == 0)
            {
                errorCode = IMAGE_ERROR_INVALID_SIZE;
                errorMessage = _T("Unsupported source layout");
                return false;
            }
            const int rows = src.Rows();
            for (int y = 0; y < rows; ++y)
                std::memcpy(dst.Data() + static_cast<size_t>(y) * rowBytes,
                    src.Data() + static_cast<size_t>(y) * rowBytes, rowBytes);
            return true;
        }

        int ret = Image::ImConvertFormat(src.Cols(), src.Rows(), src.Format(),
            src.Data(), convertFormat, dst.Data());
        if (ret != 0 && Format::IsGRAYFormat(src.Format()) &&
            convertFormat == Format::IMAGE_FORMAT_RGBA)
        {
            ExpandGrayToRgba(src, dst);
            ret = IMAGE_ERROR_OK;
        }
        if (ret != 0)
        {
            errorCode = ret;
            errorMessage = ImageErrorToString(ret);
            return false;
        }
        return true;
    }

    namespace
    {
        // Packed formats the plugin can write straight into a Mat. The channel
        // count also becomes the Mat's format tag (Adopt: 1 -> Y8, 3 -> RGB24,
        // 4 -> RGBA), so only tags derived that way are accepted here;
        // BGRA/BGR24 targets stay on the CPU path rather than returning a Mat
        // whose Format() disagrees with its pixels.
        bool PluginTargetChannels(int format, int& channels)
        {
            switch (format)
            {
            case Format::IMAGE_FORMAT_RGBA:
                channels = 4;
                return true;
            case Format::IMAGE_FORMAT_RGB24:
                channels = 3;
                return true;
            case Format::IMAGE_FORMAT_Y8:
            case Format::IMAGE_FORMAT_Y800:
                channels = 1;
                return true;
            default:
                return false;
            }
        }

        // Format::ImgFormat -> IVP_FORMAT_*, UNKNOWN for layouts the plugin
        // does not implement (tiled NV12 variants, Y16/P010 variants with a
        // different packing, RAW, file formats, ...).
        uint32_t ToIvpFormat(int format)
        {
            switch (format)
            {
            case Format::IMAGE_FORMAT_RGBA:  return IVP_FORMAT_RGBA8;
            case Format::IMAGE_FORMAT_BGRA:  return IVP_FORMAT_BGRA8;
            case Format::IMAGE_FORMAT_RGB24: return IVP_FORMAT_RGB8;
            case Format::IMAGE_FORMAT_BGR24: return IVP_FORMAT_BGR8;
            case Format::IMAGE_FORMAT_Y8:
            case Format::IMAGE_FORMAT_Y800:  return IVP_FORMAT_GRAY8;
            case Format::IMAGE_FORMAT_NV12:  return IVP_FORMAT_NV12;
            case Format::IMAGE_FORMAT_NV21:  return IVP_FORMAT_NV21;
            case Format::IMAGE_FORMAT_I420:  return IVP_FORMAT_I420;
            case Format::IMAGE_FORMAT_YUY2:  return IVP_FORMAT_YUY2;
            case Format::IMAGE_FORMAT_P010:  return IVP_FORMAT_P010;
            default:                         return IVP_FORMAT_UNKNOWN;
            }
        }
    } // namespace

    Image::Mat AllocatePluginTargetForFormat(int width, int height, int format,
        uint32_t opcode)
    {
        int channels = 0;
        if (width <= 0 || height <= 0 ||
            !PluginTargetChannels(format, channels))
            return Image::Mat();

        const size_t stride = static_cast<size_t>(width) * channels;
        const size_t bytes = stride * static_cast<size_t>(height);
        unsigned char* arena =
            Plugins::GetImagePluginClient().AllocateArenaFor(opcode, bytes);
        if (arena != nullptr)
        {
            // Ownership moves through ImageBuffer into the Mat, so the block
            // returns to the arena exactly once - when the Mat dies (or right
            // away, if Adopt rejects the buffer).
            std::shared_ptr<void> owner(arena, [](void* ptr) {
                Plugins::GetImagePluginClient().ReleaseArena(
                    static_cast<unsigned char*>(ptr));
            });
            Image::ImageBuffer buffer = Image::ImageBuffer::Wrap(arena, bytes,
                width, height, channels, stride, std::move(owner));
            Image::Mat adopted = Image::Mat::Adopt(std::move(buffer));
            if (!adopted.Empty())
                return adopted;
        }
        return Image::Mat(width, height,
            static_cast<Format::ImgFormat>(format));
    }

    Image::Mat AllocatePluginTarget(int width, int height, uint32_t opcode)
    {
        return AllocatePluginTargetForFormat(width, height,
            Format::IMAGE_FORMAT_RGBA, opcode);
    }

    Image::Mat AllocatePluginTargetForOp(uint32_t opcode, int width,
        int height)
    {
        return AllocatePluginTarget(width, height, opcode);
    }

    Image::Mat ConvertImageMatAuto(Image::Mat& src, int dstFormat,
        int& errorCode, std::string& errorMessage, bool* usedPlugin)
    {
        if (usedPlugin != nullptr)
            *usedPlugin = false;
        if (src.Empty())
        {
            errorCode = IMAGE_ERROR_NULL_POINTER;
            errorMessage = _T("Empty source image");
            return Image::Mat();
        }
        if (src.Format() == dstFormat)
            return src;

        // Same target selection as ConvertImageMat(): file formats are
        // encoded from RGBA, raw formats are written as requested.
        const int convertFormat = Format::IsNormalFormat(dstFormat)
            ? Format::IMAGE_FORMAT_RGBA : dstFormat;
        int targetChannels = 0;
        const uint32_t srcIvp = ToIvpFormat(src.Format());
        const uint32_t dstIvp = ToIvpFormat(convertFormat);
        const int width = src.Cols();
        const int height = src.Rows();
        const unsigned int srcBytes =
            Format::CalculateImageSize(width, height, src.Format());
        const unsigned int dstBytes =
            Format::CalculateImageSize(width, height, convertFormat);

        // IsContinuous() is the tight-row test the plugin needs: any stride
        // padding (Mat::Adopt with a padded buffer, a cropped view) makes it
        // false, and a padded multi-plane source is rejected outright.
        // A source that already matches the target layout is left to the CPU
        // path: an identity round trip through the GPU costs more than the
        // memcpy it replaces.
        if (src.Format() != convertFormat &&
            srcIvp != IVP_FORMAT_UNKNOWN && dstIvp != IVP_FORMAT_UNKNOWN &&
            PluginTargetChannels(convertFormat, targetChannels) &&
            Plugins::IvpFormatDimOk(srcIvp, dstIvp, width, height) &&
            src.IsContinuous() && srcBytes != 0 && dstBytes != 0)
        {
            Plugins::ImagePluginClient& client =
                Plugins::GetImagePluginClient();
            std::string reason;
            if (client.FormatConvertSupport(srcIvp, dstIvp, &reason))
            {
                Image::Mat dst = AllocatePluginTargetForFormat(width, height,
                    convertFormat, IVP_OP_FORMAT_CONVERT);
                if (!dst.Empty())
                {
                    std::string pluginError;
                    // 10s instead of the host's 120s default: a first call
                    // that cannot get a GL context (or fails the license gate)
                    // would otherwise freeze this worker for two minutes.
                    if (client.FormatConvert(src.Data(), srcBytes, width, height,
                            srcIvp, dst.Data(), dstBytes, dstIvp, pluginError,
                            10000))
                    {
                        if (usedPlugin != nullptr)
                            *usedPlugin = true;
                        return dst;
                    }
                    LOGW("format convert fell back to cpu: %s\n",
                        pluginError.c_str());
                }
            }
            else if (!reason.empty())
            {
                LOGD("format convert skipped: %s\n", reason.c_str());
            }
        }

        return ConvertImageMat(src, dstFormat, errorCode, errorMessage);
    }

    bool WriteImageFile(const std::string& path, Image::Mat& mat,
        int dstFormat, int& errorCode, std::string& errorMessage)
    {
        int ret;
        if (Format::IsNormalFormat(dstFormat))
            ret = Image::ImWrite(path, mat, dstFormat);
        else
            ret = Image::ImWrite(path, mat.Cols(), mat.Rows(), dstFormat, mat.Data());
        if (ret != 0)
        {
            errorCode = ret;
            errorMessage = ImageErrorToString(ret);
            return false;
        }
        return true;
    }

    // ========================================================================
    // High-bit-depth AVIF output
    // ========================================================================
    namespace
    {
        constexpr int kTransferPq = 16;    // nclx transfer_characteristics
        constexpr int kTransferHlg = 18;

        uint16_t ScaleBitDepth(uint32_t value, int inBits, int outBits)
        {
            if (inBits < 1) inBits = 1;
            if (inBits > 16) inBits = 16;
            if (outBits < 1) outBits = 1;
            if (outBits > 16) outBits = 16;
            const uint32_t maxIn = (1u << inBits) - 1u;
            const uint32_t maxOut = (1u << outBits) - 1u;
            if (maxIn == 0) return 0;
            if (inBits == outBits) return static_cast<uint16_t>(value);
            const uint32_t v = std::min<uint32_t>(value, maxIn);
            return static_cast<uint16_t>((v * maxOut + maxIn / 2) / maxIn);
        }

        void FillFromHbd(const Image::ImageBuffer& src,
                         const Image::ImageColorInfo& color, int targetBits,
                         HbdSourceData& out)
        {
            out.width = src.width;
            out.height = src.height;
            out.channels = src.channels;
            out.bits = targetBits;
            out.transfer = color.transferCode > 0 ? color.transferCode : 1;
            out.primaries = color.colorPrimaries > 0 ? color.colorPrimaries : 1;
            out.matrix = color.matrixCoefficients > 0 ? color.matrixCoefficients : 1;
            out.fullRange = color.fullRange;
            out.hdr = out.transfer == kTransferPq || out.transfer == kTransferHlg;
            out.peakNits = color.sourcePeakNits;

            const std::size_t channels = static_cast<std::size_t>(src.channels);
            const std::size_t rowSamples =
                static_cast<std::size_t>(src.width) * channels;
            const std::size_t strideBytes = src.stride
                ? src.stride : rowSamples * sizeof(uint16_t);
            const std::size_t strideElems = strideBytes / sizeof(uint16_t);
            const uint16_t* base = src.Data16();

            out.samples.resize(rowSamples * static_cast<std::size_t>(src.height));
            for (int y = 0; y < src.height; ++y)
            {
                const uint16_t* row =
                    base + static_cast<std::size_t>(y) * strideElems;
                const std::size_t dstRow = static_cast<std::size_t>(y) * rowSamples;
                for (std::size_t i = 0; i < rowSamples; ++i)
                    out.samples[dstRow + i] =
                        ScaleBitDepth(row[i], src.bitDepth, targetBits);
            }
        }

        void FillFrom8Bit(Image::Mat& src, int targetBits,
                          HbdSourceData& out)
        {
            const int w = src.Cols();
            const int h = src.Rows();
            const int ch = src.Channels();
            const int outCh = (ch == 4 || ch == 2) ? 4 : 3;
            const std::size_t step = src.Step();
            const unsigned char* base = src.Data();

            out.width = w;
            out.height = h;
            out.channels = outCh;
            out.bits = targetBits;
            out.transfer = 1;
            out.primaries = 1;
            out.matrix = 1;
            out.fullRange = true;
            out.hdr = false;
            out.peakNits = 0.0f;
            out.samples.resize(static_cast<std::size_t>(w) * h * outCh);

            for (int y = 0; y < h; ++y)
            {
                const unsigned char* row = base + static_cast<std::size_t>(y) * step;
                for (int x = 0; x < w; ++x)
                {
                    const unsigned char* px =
                        row + static_cast<std::size_t>(x) * static_cast<std::size_t>(ch);
                    unsigned char r8 = 0, g8 = 0, b8 = 0, a8 = 255;
                    if (ch == 1)
                    {
                        r8 = g8 = b8 = px[0];
                    }
                    else if (ch == 2)
                    {
                        r8 = g8 = b8 = px[0];
                        a8 = px[1];
                    }
                    else
                    {
                        r8 = px[0];
                        g8 = px[1];
                        b8 = px[2];
                        if (ch >= 4) a8 = px[3];
                    }

                    const std::size_t o =
                        (static_cast<std::size_t>(y) * w + x) * outCh;
                    out.samples[o + 0] = ScaleBitDepth(r8, 8, targetBits);
                    out.samples[o + 1] = ScaleBitDepth(g8, 8, targetBits);
                    out.samples[o + 2] = ScaleBitDepth(b8, 8, targetBits);
                    if (outCh == 4)
                        out.samples[o + 3] = ScaleBitDepth(a8, 8, targetBits);
                }
            }
        }
    } // namespace

    bool BuildHbdSource(const std::string& path, int inFormat,
        Image::Mat& src8, int targetBits, HbdSourceData& out,
        int& errorCode, std::string& errorMessage)
    {
        out = HbdSourceData();
        errorCode = IMAGE_ERROR_OK;
        errorMessage.clear();

        if (targetBits != 10 && targetBits != 12)
        {
            errorCode = IMAGE_ERROR_INVALID_FORMAT;
            errorMessage = _T("Unsupported output bit depth");
            return false;
        }

        if (Format::GetHighBitDepth(inFormat) > 0)
        {
            Image::ImageBuffer h;
            Image::ImageColorInfo color;
            ImageIO::ImageReader reader;
            reader.Load(path);
            if (reader.ReadFrame16(0, h, &color, 4) == IMAGE_ERROR_OK &&
                h.bitDepth > 8 && h.Valid())
            {
                FillFromHbd(h, color, targetBits, out);
                return true;
            }
        }

        if (src8.Empty() || src8.Depth() != Image::CV_8U)
        {
            errorCode = IMAGE_ERROR_EMPTY_IMAGE;
            errorMessage = _T("Source image is not available");
            return false;
        }

        // Normalise any 8-bit input (RGBA/RGB/gray/raw) to interleaved RGBA so
        // the 8-bit -> N-bit expansion can treat pixels uniformly.
        if (src8.Format() == Format::IMAGE_FORMAT_RGBA)
        {
            FillFrom8Bit(src8, targetBits, out);
            return true;
        }

        Image::Mat rgba = ConvertImageMat(src8, Format::IMAGE_FORMAT_RGBA,
            errorCode, errorMessage);
        if (rgba.Empty())
        {
            if (errorMessage.empty())
                errorMessage = _T("Failed to convert source image");
            return false;
        }
        FillFrom8Bit(rgba, targetBits, out);
        return true;
    }

    bool WriteHbdImage(const std::string& path, const HbdSourceData& data,
        int targetBits, int& errorCode, std::string& errorMessage)
    {
        errorCode = IMAGE_ERROR_OK;
        errorMessage.clear();

        if (data.samples.empty() || data.width <= 0 || data.height <= 0)
        {
            errorCode = IMAGE_ERROR_EMPTY_IMAGE;
            errorMessage = _T("Source image is not available");
            return false;
        }
        if (!ImageIO::ImageWriter::SupportsHighBitDepthWrite())
        {
            errorCode = IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
            errorMessage = HeifWrite16LastError();
            if (errorMessage.empty())
                errorMessage = _T("10/12-bit AVIF output is not available");
            return false;
        }

        HeifWrite16Options options{};
        options.struct_size = static_cast<int>(sizeof(HeifWrite16Options));
        options.quality = 90;
        options.speed = 6;
        options.threads = 0;
        options.full_chroma = 1;
        options.bit_depth = targetBits;
        options.channels = data.channels;
        options.transfer = data.transfer;
        options.color_primaries = data.primaries;
        options.matrix_coefficients = data.matrix;
        options.full_range = data.fullRange ? 1 : 0;
        options.peak_nits = data.hdr
            ? (data.peakNits > 0.0f ? data.peakNits : 1000.0f) : 0.0f;
        options.min_nits = 0.005f;

        ImageIO::ImageWriter writer("avif");
        if (!writer.Write16(path, data.width, data.height,
                data.samples.data(), &options))
        {
            errorCode = IMAGE_ERROR_FILE_WRITE_FAILED;
            errorMessage = HeifWrite16LastError();
            if (errorMessage.empty())
                errorMessage = ImageErrorToString(errorCode);
            return false;
        }
        return true;
    }

    // ========================================================================
    // Path / format helpers
    // ========================================================================
    bool IsRawInputFormat(int format)
    {
        return Format::IsYUVFormat(format) || Format::IsRGBFormat(format) ||
            Format::IsRAWFormat(format) || Format::IsGRAYFormat(format);
    }

    static std::string BuildConvertOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat)
    {
        return BuildOutputPath(inputPath, outputDir, std::string(),
            FormatExtension(outputFormat));
    }

    std::string BuildScaleOutputPath(const std::string& inputPath,
        const std::string& outputDir, int format)
    {
        std::string extension = SourceExtension(inputPath);
        if (extension.empty())
            extension = FormatExtension(format);
        return BuildOutputPath(inputPath, outputDir, kScaledSuffix, extension);
    }

    std::string BuildPostOutputPath(const std::string& inputPath,
        const std::string& outputDir, int format)
    {
        std::string extension = SourceExtension(inputPath);
        if (extension.empty())
            extension = FormatExtension(format);
        return BuildOutputPath(inputPath, outputDir, kPostSuffix, extension);
    }

    // ========================================================================
    // BatchProgress
    // ========================================================================
    BatchProgress::~BatchProgress()
    {
        Cancel();
        Join();
    }

    void BatchProgress::Reset(int totalCount)
    {
        running.store(false);
        progress.store(0);
        current.store(0);
        total.store(totalCount);
        successCount.store(0);
        failCount.store(0);
    }

    void BatchProgress::Cancel()
    {
        running.store(false);
    }

    void BatchProgress::Join()
    {
        if (thread.joinable())
            thread.join();
    }

    // ========================================================================
    // Batch conversion worker
    // ========================================================================
    void BatchConvertJob::ScanFiles()
    {
        if (progress.running.load())
            return;

        std::vector<BatchFileItem> scanned;
        if (IsDirectoryPath(inputDir) && IsDirectoryPath(outputDir))
        {
            const std::vector<std::string> extensions =
                Format::GetExtensionsFromFormat(settings.inputFormat);
            std::vector<std::string> files =
                ScanDirectoryByExtensions(inputDir, extensions);
            std::sort(files.begin(), files.end());

            scanned.reserve(files.size());
            for (const auto& file : files)
            {
                BatchFileItem item;
                item.inFile = file;
                item.outFile = BuildConvertOutputPath(file, outputDir,
                    settings.outputFormat);
                scanned.push_back(item);
            }
        }

        {
            std::lock_guard<std::mutex> lock(progress.resultMutex);
            items = std::move(scanned);
        }
        progress.Reset(static_cast<int>(items.size()));
    }

    void BatchConvertJob::Start()
    {
        if (progress.running.load() || items.empty())
            return;

        Join();
        {
            std::lock_guard<std::mutex> lock(progress.resultMutex);
            for (auto& item : items)
            {
                item.proStatus = BATCH_STATUS_NONE;
                item.errorMessage.clear();
            }
        }
        progress.Reset(static_cast<int>(items.size()));
        progress.running = true;
        progress.thread = std::thread(&BatchConvertJob::Run, this, settings);
    }

    void BatchConvertJob::Cancel()
    {
        progress.Cancel();
    }

    void BatchConvertJob::Join()
    {
        progress.Join();
    }

    bool BatchConvertJob::IsRunning() const
    {
        return progress.running.load();
    }

    void BatchConvertJob::Run(BatchConvertJob* job,
        BatchConvertSettings settings)
    {
        const int total = static_cast<int>(job->items.size());
        LOGI("batch convert start: %d files, format %d -> %d",
            total, settings.inputFormat, settings.outputFormat);

        for (int index = 0; index < total; ++index)
        {
            if (!job->progress.running.load())
                break; // cancelled

            BatchFileItem& item = job->items[index];
            const std::string inPath = item.inFile;
            const std::string outPath = item.outFile;

            int errorCode = IMAGE_ERROR_OK;
            std::string errorMessage;
            Image::Mat src = ReadSourceImage(inPath, settings.inputFormat,
                settings.inputWidth, settings.inputHeight, 0,
                errorCode, errorMessage);

            bool success = false;
            if (!src.Empty())
            {
                const int hbdBits = Format::GetHighBitDepth(settings.outputFormat);
                if (hbdBits > 0)
                {
                    HbdSourceData hbd;
                    if (BuildHbdSource(inPath, settings.inputFormat, src,
                            hbdBits, hbd, errorCode, errorMessage))
                    {
                        success = WriteHbdImage(outPath, hbd,
                            hbdBits, errorCode, errorMessage);
                    }
                }
                else
                {
                    Image::Mat out = ConvertImageMatAuto(src,
                        settings.outputFormat, errorCode, errorMessage);
                    success = !out.Empty() &&
                        WriteImageFile(outPath, out, settings.outputFormat,
                            errorCode, errorMessage);
                }
            }
            if (success)
            {
                {
                    std::lock_guard<std::mutex> lock(job->progress.resultMutex);
                    item.proStatus = BATCH_STATUS_SUCCESS;
                    item.errorMessage.clear();
                }
                job->progress.successCount++;
            }
            else
            {
                if (errorMessage.empty())
                    errorMessage = _T("Failed to convert image");
                {
                    std::lock_guard<std::mutex> lock(job->progress.resultMutex);
                    item.proStatus = BATCH_STATUS_FAILED;
                    item.errorMessage = errorMessage;
                }
                job->progress.failCount++;
                LOGE("batch convert failed: %s -> %s (%s)",
                    inPath.c_str(), outPath.c_str(), errorMessage.c_str());
            }

            job->progress.current = index + 1;
            job->progress.progress = total > 0
                ? ((index + 1) * 100) / total : 100;
        }

        job->progress.running = false;
        LOGI("batch convert done: %d ok, %d failed",
            job->progress.successCount.load(), job->progress.failCount.load());
    }

    // ========================================================================
    // Batch scaling helpers
    // ========================================================================
    bool IsScaleFactorValid(const BatchScaleSettings& settings)
    {
        for (int i = 0; i < kScaleFactorCount; ++i)
        {
            if (settings.factorNum == kScaleFactors[i].num &&
                settings.factorDen == kScaleFactors[i].den)
                return true;
        }
        return false;
    }

    bool ComputeTargetSize(int srcWidth, int srcHeight,
        int factorNum, int factorDen,
        int& dstWidth, int& dstHeight, std::string& errorMessage)
    {
        if (srcWidth <= 0 || srcHeight <= 0)
        {
            errorMessage = _T("Invalid source image dimensions");
            return false;
        }
        if (factorNum <= 0 || factorDen <= 0)
        {
            errorMessage = _T("Invalid scale factor");
            return false;
        }
        if (!ComputeScaleTargetSize(srcWidth, srcHeight,
            factorNum, factorDen, dstWidth, dstHeight))
        {
            errorMessage = _T("Output size exceeds the limit");
            return false;
        }
        return true;
    }

    void AdjustTargetSizeForFormat(int format, int& width, int& height)
    {
        int blockWidth = 0;
        int blockHeight = 0;
        if (Format::GetTiledBlockSize(format, blockWidth, blockHeight) &&
            blockWidth > 0 && blockHeight > 0)
        {
            width = std::max(blockWidth, (width / blockWidth) * blockWidth);
            height = std::max(blockHeight, (height / blockHeight) * blockHeight);
            return;
        }
        if (Format::IsYUVFormat(format))
        {
            // Sub-sampled YUV formats need chroma-aligned dimensions.
            width = std::max(2, width & ~1);
            height = std::max(2, height & ~1);
        }
    }

    static bool ScaleMat(const Image::Mat& src, int dstWidth, int dstHeight,
        int interpolation, Image::Mat& dst, std::string& errorMessage)
    {
        if (src.Empty())
        {
            errorMessage = _T("Empty source image");
            return false;
        }

        Image::Mat source = src;
        if (!source.IsContinuous())
            source = source.Clone();
        if (source.Empty())
        {
            errorMessage = _T("Failed to copy source image");
            return false;
        }

        Image::Mat result;
        try
        {
            result = Image::Mat(dstWidth, dstHeight,
                static_cast<Format::ImgFormat>(source.Format()));
        }
        catch (const std::exception& exception)
        {
            errorMessage = exception.what();
            return false;
        }
        if (result.Empty())
        {
            errorMessage = _T("Failed to allocate target image");
            return false;
        }

        ImageProcess::ImageBufferView srcView;
        srcView.data = source.Data();
        srcView.width = source.Cols();
        srcView.height = source.Rows();
        srcView.format = source.Format();

        ImageProcess::ImageBufferView dstView;
        dstView.data = result.Data();
        dstView.width = result.Cols();
        dstView.height = result.Rows();
        dstView.format = result.Format();

        ImageProcess::ScaleOptions options;
        options.borderMode = ImageProcess::BorderMode::Clamp;
        switch (interpolation)
        {
        case SCALE_INTERPOLATION_NEAREST:
            options.interpolation = ImageProcess::Interpolation::Nearest;
            break;
        case SCALE_INTERPOLATION_BILINEAR:
            options.interpolation = ImageProcess::Interpolation::Bilinear;
            break;
        default:
            options.interpolation = ImageProcess::Interpolation::Bicubic;
            break;
        }

        if (ImageProcess::ScaleImage(srcView, dstView, options) != 0)
        {
            errorMessage = _T("Image scaling failed");
            return false;
        }

        dst = result;
        return true;
    }

    static bool ScaleOneFile(const BatchScaleSettings& settings,
        const BatchFileItem& item, std::string& errorMessage)
    {
        const bool rawInput = IsRawInputFormat(settings.inputFormat);
        const bool yuvInput = Format::IsYUVFormat(settings.inputFormat);
        int errorCode = 0;
        std::string readError;

        Image::Mat src = ReadSourceImage(item.inFile,
            settings.inputFormat,
            rawInput ? settings.inputWidth : 0,
            rawInput ? settings.inputHeight : 0,
            0, errorCode, readError);
        if (src.Empty())
        {
            errorMessage = readError.empty()
                ? _T("Failed to read source image") : readError;
            return false;
        }

        int dstWidth = 0;
        int dstHeight = 0;
        if (!ComputeTargetSize(src.Cols(), src.Rows(),
            settings.factorNum, settings.factorDen,
            dstWidth, dstHeight, errorMessage))
        {
            return false;
        }
        if (rawInput)
        {
            AdjustTargetSizeForFormat(settings.inputFormat, dstWidth, dstHeight);
            if (Format::CalculateImageSize(dstWidth, dstHeight,
                settings.inputFormat) == 0)
            {
                errorMessage = _T("Unsupported target size for raw format");
                return false;
            }
        }

        Image::Mat output;
        bool gpuScaled = false;
        // 2x/4x upscales prefer Anime4K; the CPU bicubic path below stays as
        // the fallback (and as the only path for 1/2x and 1/4x, which the
        // plugin does not implement).
        const bool upscale = settings.factorDen == 1 &&
            (settings.factorNum == 2 || settings.factorNum == 4);
        Plugins::ImagePluginClient& client = Plugins::GetImagePluginClient();
        if (settings.useGpu && upscale && client.Available() &&
            client.HasOp(IVP_OP_SCALE))
        {
            Image::Mat rgba = ConvertImageMatAuto(src,
                Format::IMAGE_FORMAT_RGBA, errorCode, readError);
            if (!rgba.Empty() && rgba.IsContinuous())
            {
                Image::Mat dst = AllocatePluginTargetForOp(IVP_OP_SCALE,
                    dstWidth, dstHeight);
                if (!dst.Empty())
                {
                    Plugins::ScaleParams params;
                    params.preset = settings.preset;
                    params.allowApproximate = true;
                    params.maxTextureMb = settings.maxTextureMb;
                    std::string pluginError;
                    if (client.Scale(rgba.Data(), rgba.Cols(), rgba.Rows(),
                            dst.Data(), dstWidth, dstHeight, params,
                            pluginError))
                    {
                        // The batch writes back in the input layout, so undo
                        // the RGBA round trip before the file is encoded.
                        Image::Mat back = ConvertImageMatAuto(dst, src.Format(),
                            errorCode, readError);
                        if (!back.Empty())
                        {
                            output = back;
                            gpuScaled = true;
                        }
                        else
                        {
                            LOGW("batch scale: output conversion failed (%s)\n",
                                readError.c_str());
                        }
                    }
                    else
                    {
                        LOGW("batch scale: plugin failed (%s), using cpu\n",
                            pluginError.c_str());
                    }
                }
            }
        }

        if (!gpuScaled)
        {
            if (yuvInput)
            {
                Image::Mat rgba = ConvertImageMatAuto(src,
                    Format::IMAGE_FORMAT_RGBA, errorCode, readError);
                if (rgba.Empty())
                {
                    errorMessage = readError.empty()
                        ? _T("Failed to convert source image") : readError;
                    return false;
                }

                Image::Mat scaledRgba;
                if (!ScaleMat(rgba, dstWidth, dstHeight,
                    settings.interpolation, scaledRgba, errorMessage))
                {
                    return false;
                }

                output = ConvertImageMatAuto(scaledRgba, src.Format(),
                    errorCode, readError);
                if (output.Empty())
                {
                    errorMessage = readError.empty()
                        ? _T("Failed to convert scaled image") : readError;
                    return false;
                }
            }
            else if (!ScaleMat(src, dstWidth, dstHeight,
                settings.interpolation, output, errorMessage))
            {
                return false;
            }
        }

        // Tail switch: the resized image is handed to the plugin's video post
        // chain (denoise / sharpen) before it is encoded. This runs after the
        // CPU path too, so the effect also applies to 1/2x and 1/4x downscales
        // the plugin cannot scale itself. A failure keeps the resized image and
        // only logs: losing the whole file over an optional pass would be worse
        // than shipping it without the effect.
        if (settings.postEnabled && !output.Empty())
        {
            const bool postHasStage =
                settings.postDenoise != IVP_DENOISE_OFF ||
                settings.postSharpen != IVP_SHARPEN_OFF;
            Plugins::ImagePluginClient& postClient =
                Plugins::GetImagePluginClient();
            if (!postHasStage)
            {
                LOGW("batch scale: post-process enabled without a stage\n");
            }
            else if (!postClient.Available() ||
                !postClient.HasOp(IVP_OP_POSTPROCESS))
            {
                LOGW("batch scale: post-process skipped (%s)\n",
                    postClient.LastError().c_str());
            }
            else if (output.IsContinuous())
            {
                Image::Mat rgba = ConvertImageMatAuto(output,
                    Format::IMAGE_FORMAT_RGBA, errorCode, readError);
                if (rgba.Empty() || !rgba.IsContinuous())
                {
                    LOGW("batch scale: post-process rgba conversion failed "
                        "(%s)\n", readError.c_str());
                }
                else
                {
                    Image::Mat post = AllocatePluginTargetForOp(
                        IVP_OP_POSTPROCESS, dstWidth, dstHeight);
                    Plugins::PostprocessParams params;
                    params.denoise = settings.postDenoise;
                    params.sharpen = settings.postSharpen;
                    std::string pluginError;
                    if (post.Empty())
                    {
                        LOGW("batch scale: post-process target allocation "
                            "failed\n");
                    }
                    else if (!postClient.Postprocess(rgba.Data(), dstWidth,
                            dstHeight, post.Data(), params, pluginError))
                    {
                        LOGW("batch scale: post-process failed (%s)\n",
                            pluginError.c_str());
                    }
                    else
                    {
                        Image::Mat back = ConvertImageMatAuto(post,
                            src.Format(), errorCode, readError);
                        if (back.Empty())
                        {
                            LOGW("batch scale: post-process output "
                                "conversion failed (%s)\n", readError.c_str());
                        }
                        else
                        {
                            output = back;
                        }
                    }
                }
            }
        }

        if (!WriteImageFile(item.outFile, output,
            settings.inputFormat, errorCode, readError))
        {
            errorMessage = readError.empty()
                ? _T("Failed to write output image") : readError;
            return false;
        }
        return true;
    }

    // ========================================================================
    // Batch scaling job
    // ========================================================================
    std::string BatchScaleJob::BuildScanSignature() const
    {
        std::string signature = inputDir;
        signature += '\n';
        signature += outputDir;
        signature += '\n';
        signature += std::to_string(settings.inputFormat);
        if (IsRawInputFormat(settings.inputFormat))
        {
            signature += '\n';
            signature += std::to_string(settings.inputWidth);
            signature += 'x';
            signature += std::to_string(settings.inputHeight);
        }
        return signature;
    }

    bool BatchScaleJob::CanStart() const
    {
        if (progress.running.load() || items.empty())
            return false;
        if (!IsScaleFactorValid(settings))
            return false;
        return !scanSignature.empty() &&
            scanSignature == BuildScanSignature();
    }

    void BatchScaleJob::ScanFiles()
    {
        if (progress.running.load())
            return;

        std::vector<BatchFileItem> scanned;
        std::string message;
        if (!IsDirectoryPath(inputDir))
        {
            message = _T("Input directory does not exist.");
        }
        else if (!IsDirectoryPath(outputDir))
        {
            message = _T("Output directory does not exist.");
        }
        else
        {
            const std::vector<std::string> extensions =
                Format::GetExtensionsFromFormat(settings.inputFormat);
            std::vector<std::string> files =
                ScanDirectoryByExtensions(inputDir, extensions);
            std::sort(files.begin(), files.end());

            scanned.reserve(files.size());
            for (const auto& file : files)
            {
                BatchFileItem item;
                item.inFile = file;
                item.outFile = BuildScaleOutputPath(file, outputDir,
                    settings.inputFormat);
                scanned.push_back(item);
            }
            if (scanned.empty())
                message = _T("No matching files found.");
        }

        {
            std::lock_guard<std::mutex> lock(progress.resultMutex);
            items = std::move(scanned);
        }
        scanMessage = message;
        progress.Reset(static_cast<int>(items.size()));
        scanSignature = BuildScanSignature();
    }

    void BatchScaleJob::Start()
    {
        if (!CanStart())
            return;

        Join();
        {
            std::lock_guard<std::mutex> lock(progress.resultMutex);
            for (auto& item : items)
            {
                item.proStatus = BATCH_STATUS_NONE;
                item.errorMessage.clear();
            }
        }
        progress.Reset(static_cast<int>(items.size()));
        progress.running = true;
        progress.thread = std::thread(&BatchScaleJob::Run, this, settings);
    }

    void BatchScaleJob::Cancel()
    {
        progress.Cancel();
    }

    void BatchScaleJob::Join()
    {
        progress.Join();
    }

    bool BatchScaleJob::IsRunning() const
    {
        return progress.running.load();
    }

    void BatchScaleJob::Run(BatchScaleJob* job, BatchScaleSettings settings)
    {
        const int total = static_cast<int>(job->items.size());
        job->progress.total = total;
        job->progress.current = 0;
        job->progress.progress = 0;

        for (int index = 0; index < total; ++index)
        {
            if (!job->progress.running.load())
                break;

            BatchFileItem& item = job->items[index];
            std::string errorMessage;
            const bool success = ScaleOneFile(settings, item, errorMessage);

            {
                std::lock_guard<std::mutex> lock(job->progress.resultMutex);
                item.proStatus = success
                    ? BATCH_STATUS_SUCCESS : BATCH_STATUS_FAILED;
                item.errorMessage = errorMessage;
            }

            if (success)
                job->progress.successCount++;
            else
                job->progress.failCount++;

            job->progress.current = index + 1;
            job->progress.progress = total > 0
                ? ((index + 1) * 100) / total : 100;
        }

        job->progress.running = false;
    }

    // ========================================================================
    // Batch post-process job
    // ========================================================================
    bool BatchPostSettings::HasStage() const
    {
        return denoise != IVP_DENOISE_OFF || sharpen != IVP_SHARPEN_OFF;
    }

    static bool PostOneFile(const BatchPostSettings& settings,
        const BatchFileItem& item, std::string& errorMessage)
    {
        // No CPU counterpart exists for IVP_OP_POSTPROCESS, so an unavailable
        // plugin is a per-file failure rather than a silent passthrough: a
        // batch that quietly copied every file would look like it worked.
        Plugins::ImagePluginClient& client = Plugins::GetImagePluginClient();
        if (!client.Available() || !client.HasOp(IVP_OP_POSTPROCESS))
        {
            errorMessage = _T("Post-process requires the imagegl plugin");
            return false;
        }

        const bool rawInput = IsRawInputFormat(settings.inputFormat);
        int errorCode = 0;
        std::string readError;
        Image::Mat src = ReadSourceImage(item.inFile, settings.inputFormat,
            rawInput ? settings.inputWidth : 0,
            rawInput ? settings.inputHeight : 0, 0, errorCode, readError);
        if (src.Empty())
        {
            errorMessage = readError.empty()
                ? _T("Failed to read source image") : readError;
            return false;
        }

        Image::Mat rgba = ConvertImageMatAuto(src, Format::IMAGE_FORMAT_RGBA,
            errorCode, readError);
        if (rgba.Empty() || !rgba.IsContinuous())
        {
            errorMessage = readError.empty()
                ? _T("Failed to convert source image") : readError;
            return false;
        }

        Image::Mat post = AllocatePluginTargetForOp(IVP_OP_POSTPROCESS,
            rgba.Cols(), rgba.Rows());
        if (post.Empty())
        {
            errorMessage = _T("Failed to allocate plugin buffer");
            return false;
        }

        Plugins::PostprocessParams params;
        params.denoise = settings.denoise;
        params.sharpen = settings.sharpen;
        params.maxTextureMb = settings.maxTextureMb;

        std::string pluginError;
        if (!client.Postprocess(rgba.Data(), rgba.Cols(), rgba.Rows(),
                post.Data(), params, pluginError))
        {
            errorMessage = pluginError.empty()
                ? _T("Post-process failed") : pluginError;
            return false;
        }

        // The plugin works on RGBA8, so the result has to come back to the
        // source layout before it is encoded.
        Image::Mat output = ConvertImageMatAuto(post, src.Format(), errorCode,
            readError);
        if (output.Empty())
        {
            errorMessage = readError.empty()
                ? _T("Failed to convert post-processed image") : readError;
            return false;
        }

        if (!WriteImageFile(item.outFile, output, settings.inputFormat,
            errorCode, readError))
        {
            errorMessage = readError.empty()
                ? _T("Failed to write output image") : readError;
            return false;
        }
        return true;
    }

    std::string BatchPostJob::BuildScanSignature() const
    {
        std::string signature = inputDir;
        signature += '\n';
        signature += outputDir;
        signature += '\n';
        signature += std::to_string(settings.inputFormat);
        if (IsRawInputFormat(settings.inputFormat))
        {
            signature += '\n';
            signature += std::to_string(settings.inputWidth);
            signature += 'x';
            signature += std::to_string(settings.inputHeight);
        }
        return signature;
    }

    bool BatchPostJob::CanStart() const
    {
        if (progress.running.load() || items.empty())
            return false;
        // The plugin rejects an all-OFF config, so refuse before spawning a job
        // that would fail on every file.
        if (!settings.HasStage())
            return false;
        return !scanSignature.empty() &&
            scanSignature == BuildScanSignature();
    }

    void BatchPostJob::ScanFiles()
    {
        if (progress.running.load())
            return;

        std::vector<BatchFileItem> scanned;
        std::string message;
        if (!IsDirectoryPath(inputDir))
        {
            message = _T("Input directory does not exist.");
        }
        else if (!IsDirectoryPath(outputDir))
        {
            message = _T("Output directory does not exist.");
        }
        else
        {
            const std::vector<std::string> extensions =
                Format::GetExtensionsFromFormat(settings.inputFormat);
            std::vector<std::string> files =
                ScanDirectoryByExtensions(inputDir, extensions);
            std::sort(files.begin(), files.end());

            scanned.reserve(files.size());
            for (const auto& file : files)
            {
                BatchFileItem item;
                item.inFile = file;
                item.outFile = BuildPostOutputPath(file, outputDir,
                    settings.inputFormat);
                scanned.push_back(item);
            }
            if (scanned.empty())
                message = _T("No matching files found.");
        }

        {
            std::lock_guard<std::mutex> lock(progress.resultMutex);
            items = std::move(scanned);
        }
        scanMessage = message;
        progress.Reset(static_cast<int>(items.size()));
        scanSignature = BuildScanSignature();
    }

    void BatchPostJob::Start()
    {
        if (!CanStart())
            return;

        Join();
        {
            std::lock_guard<std::mutex> lock(progress.resultMutex);
            for (auto& item : items)
            {
                item.proStatus = BATCH_STATUS_NONE;
                item.errorMessage.clear();
            }
        }
        progress.Reset(static_cast<int>(items.size()));
        progress.running = true;
        progress.thread = std::thread(&BatchPostJob::Run, this, settings);
    }

    void BatchPostJob::Cancel()
    {
        progress.Cancel();
    }

    void BatchPostJob::Join()
    {
        progress.Join();
    }

    bool BatchPostJob::IsRunning() const
    {
        return progress.running.load();
    }

    void BatchPostJob::Run(BatchPostJob* job, BatchPostSettings settings)
    {
        const int total = static_cast<int>(job->items.size());
        job->progress.total = total;
        job->progress.current = 0;
        job->progress.progress = 0;

        for (int index = 0; index < total; ++index)
        {
            if (!job->progress.running.load())
                break;

            BatchFileItem& item = job->items[index];
            std::string errorMessage;
            const bool success = PostOneFile(settings, item, errorMessage);

            {
                std::lock_guard<std::mutex> lock(job->progress.resultMutex);
                item.proStatus = success
                    ? BATCH_STATUS_SUCCESS : BATCH_STATUS_FAILED;
                item.errorMessage = errorMessage;
            }

            if (success)
                job->progress.successCount++;
            else
                job->progress.failCount++;

            job->progress.current = index + 1;
            job->progress.progress = total > 0
                ? ((index + 1) * 100) / total : 100;
        }

        job->progress.running = false;
    }

} // namespace Application
