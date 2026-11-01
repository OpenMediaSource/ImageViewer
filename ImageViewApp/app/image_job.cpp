// Pure CPU image jobs. No ImGui / OpenGL code belongs in this file.
//
// The synchronous read/convert/write core is shared by the viewer loader, the
// per-image "Image Trans" action and both batch modes. The batch workers only
// touch job state under BatchProgress::resultMutex.

#include "image_job.h"

#include "app.h"
#include "i18n.h"

#include "imagedefines.h"
#include "imagepixel.h"
#include "imageprocess.h"
#include "imageutils.h"
#include "log.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <exception>
#include <mutex>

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

    // CPU ImConvertFormat has no grayscale<->RGB branch (the GPU converter
    // does, but only above 1080p). Expanding Y8/Y800/Y16 to RGBA keeps
    // grayscale raw inputs usable for normal-format output (PNG/JPEG/...).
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
    // Path / format helpers
    // ========================================================================
    bool IsRawInputFormat(int format)
    {
        return Format::IsYUVFormat(format) || Format::IsRGBFormat(format) ||
            Format::IsRAWFormat(format) || Format::IsGRAYFormat(format);
    }

    static std::string Lowercase(std::string text)
    {
        std::transform(text.begin(), text.end(), text.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    static std::string JoinPath(const std::string& directory,
        const std::string& name)
    {
#ifdef _WIN32
        const char separator = '\\';
#else
        const char separator = '/';
#endif
        if (directory.empty())
            return name;
        const char last = directory.back();
        if (last == '/' || last == '\\')
            return directory + name;
        return directory + separator + name;
    }

    static std::string FileStem(const std::string& inputPath)
    {
        std::string fileName = ImageUtils::GetFileName(inputPath);
        const size_t dot = fileName.find_last_of('.');
        std::string stem = (dot == std::string::npos || dot == 0)
            ? fileName : fileName.substr(0, dot);
        if (stem.empty())
            stem = "image";
        return stem;
    }

    static std::string FormatExtension(int format)
    {
        const std::vector<std::string> extensions =
            Format::GetExtensionsFromFormat(format);
        if (!extensions.empty())
            return extensions.front();

        return Lowercase(Format::MapFormatToString(format));
    }

    static std::string BuildConvertOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat)
    {
        std::string extension = FormatExtension(outputFormat);
        if (extension.empty())
            extension = "bin";
        return JoinPath(outputDir, FileStem(inputPath) + "." + extension);
    }

    std::string BuildScaleOutputPath(const std::string& inputPath,
        const std::string& outputDir, int format)
    {
        std::string extension = ImageUtils::GetFileExtension(inputPath);
        if (extension.empty())
            extension = FormatExtension(format);
        if (extension.empty())
            extension = "bin";
        return JoinPath(outputDir,
            FileStem(inputPath) + kScaledSuffix + "." + extension);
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
            Image::Mat out;
            if (!src.Empty())
                out = ConvertImageMat(src, settings.outputFormat,
                    errorCode, errorMessage);

            const bool success = !out.Empty() &&
                WriteImageFile(outPath, out, settings.outputFormat,
                    errorCode, errorMessage);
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
    bool IsTargetSizeValid(const BatchScaleSettings& settings)
    {
        return settings.targetWidth > 0 && settings.targetHeight > 0 &&
            settings.targetWidth <= kMaxScaleDimension &&
            settings.targetHeight <= kMaxScaleDimension;
    }

    bool ComputeTargetSize(int srcWidth, int srcHeight,
        int targetWidth, int targetHeight, bool allowUpscale,
        int& dstWidth, int& dstHeight, std::string& errorMessage)
    {
        if (srcWidth <= 0 || srcHeight <= 0)
        {
            errorMessage = _T("Invalid source image dimensions");
            return false;
        }
        if (targetWidth <= 0 || targetHeight <= 0 ||
            targetWidth > kMaxScaleDimension || targetHeight > kMaxScaleDimension)
        {
            errorMessage = _T("Target size must be between 1 and 16384");
            return false;
        }

        double scale = std::min(static_cast<double>(targetWidth) / srcWidth,
            static_cast<double>(targetHeight) / srcHeight);
        if (!allowUpscale)
            scale = std::min(scale, 1.0);

        dstWidth = static_cast<int>(std::lround(srcWidth * scale));
        dstHeight = static_cast<int>(std::lround(srcHeight * scale));
        dstWidth = std::max(dstWidth, 1);
        dstHeight = std::max(dstHeight, 1);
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
            settings.targetWidth, settings.targetHeight,
            settings.allowUpscale, dstWidth, dstHeight, errorMessage))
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
        if (yuvInput)
        {
            Image::Mat rgba = ConvertImageMat(src, Format::IMAGE_FORMAT_RGBA,
                errorCode, readError);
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

            output = ConvertImageMat(scaledRgba, src.Format(),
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
        if (!IsTargetSizeValid(settings))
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

} // namespace Application
