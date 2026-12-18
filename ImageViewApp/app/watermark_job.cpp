#include "watermark_job.h"

#include "app.h"
#include "i18n.h"
#include "job_utils.h"

#include "imageplugin_client.h"

#include "imagedefines.h"
#include "imageformat.h"
#include "imageprocess.h"
#include "log.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <mutex>
#include <utility>

namespace Application
{
    namespace
    {
        std::vector<std::string> BuildImageExtensions(
            const std::vector<int>& formats)
        {
            std::vector<std::string> extensions;
            for (int format : formats)
            {
                if (!Format::IsNormalFormat(format))
                    continue;
                const std::vector<std::string> formatExtensions =
                    Format::GetExtensionsFromFormat(format);
                for (std::string extension : formatExtensions)
                {
                    if (!extension.empty() && extension.front() == '.')
                        extension.erase(extension.begin());
                    std::transform(extension.begin(), extension.end(),
                        extension.begin(), [](unsigned char c) {
                            return static_cast<char>(std::tolower(c));
                        });
                    if (!extension.empty()
                        && std::find(extensions.begin(), extensions.end(),
                            extension) == extensions.end())
                    {
                        extensions.push_back(extension);
                    }
                }
            }
            std::sort(extensions.begin(), extensions.end());
            return extensions;
        }

        bool IsPrintableAscii(const std::string& text)
        {
            for (unsigned char ch : text)
            {
                if (ch < 0x20 || ch > 0x7e)
                    return false;
            }
            return true;
        }

        std::string BuildOutputPathForFormat(const std::string& inputPath,
            const std::string& outputDir, int requestedFormat, int srcFormat)
        {
            const int pathFormat = (requestedFormat == 0 &&
                Format::IsFormatWritable(srcFormat))
                ? 0 : (requestedFormat != 0 ? requestedFormat :
                    Format::IMAGE_FORMAT_PNG);
            return BuildWatermarkOutputPath(inputPath, outputDir, pathFormat);
        }
    } // namespace

    bool ValidateWatermarkSettings(const BatchWatermarkSettings& settings,
        std::string& errorMessage)
    {
        if (settings.text.empty())
        {
            errorMessage = _T("Watermark text is empty.");
            return false;
        }
        if (settings.text.size() > 128)
        {
            errorMessage = _T("Watermark text must be at most 128 characters.");
            return false;
        }
        if (!IsPrintableAscii(settings.text))
        {
            errorMessage = _T("Watermark text must be printable ASCII.");
            return false;
        }
        if (settings.fontPixelHeight < 8 || settings.fontPixelHeight > 512)
        {
            errorMessage = _T("Font height must be between 8 and 512.");
            return false;
        }
        for (int i = 0; i < 3; ++i)
        {
            if (!std::isfinite(settings.color[i]) ||
                settings.color[i] < 0.0f || settings.color[i] > 1.0f)
            {
                errorMessage = _T("Watermark color is invalid.");
                return false;
            }
        }
        if (!std::isfinite(settings.opacity) ||
            settings.opacity <= 0.0f || settings.opacity > 1.0f)
        {
            errorMessage = _T("Watermark opacity must be in (0, 1].");
            return false;
        }
        if (!std::isfinite(settings.centerX) ||
            !std::isfinite(settings.centerY) ||
            settings.centerX < 0.0f || settings.centerX > 1.0f ||
            settings.centerY < 0.0f || settings.centerY > 1.0f)
        {
            errorMessage = _T("Watermark center must be in [0, 1].");
            return false;
        }
        if (!std::isfinite(settings.height) ||
            settings.height <= 0.0f || settings.height > 1.0f)
        {
            errorMessage = _T("Watermark height must be in (0, 1].");
            return false;
        }
        if (!std::isfinite(settings.rotationDegrees))
        {
            errorMessage = _T("Watermark rotation is invalid.");
            return false;
        }
        if (settings.tile != 0 && settings.tile != 1)
        {
            errorMessage = _T("Watermark tile flag is invalid.");
            return false;
        }
        if (!std::isfinite(settings.tileSpacing) ||
            settings.tileSpacing < 0.0f)
        {
            errorMessage = _T("Watermark tile spacing is invalid.");
            return false;
        }
        if (settings.outputFormat != 0 &&
            (!Format::IsNormalFormat(settings.outputFormat) ||
                !Format::IsFormatWritable(settings.outputFormat)))
        {
            errorMessage = _T("Output format is not writable.");
            return false;
        }
        errorMessage.clear();
        return true;
    }

    std::string BuildWatermarkOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat)
    {
        return BuildOutputPath(inputPath, outputDir, kWatermarkedSuffix,
            OutputExtension(inputPath, outputFormat));
    }

    std::string BatchWatermarkJob::BuildScanSignature() const
    {
        std::string signature = inputDir;
        signature += '\n';
        signature += outputDir;
        signature += '\n';
        signature += std::to_string(settings.outputFormat);
        for (const std::string& extension : BuildImageExtensions(
            supportedFormats))
        {
            signature += '\n';
            signature += extension;
        }
        return signature;
    }

    bool BatchWatermarkJob::CanStart() const
    {
        if (progress.running.load() || items.empty())
            return false;
        std::string errorMessage;
        if (!ValidateWatermarkSettings(settings, errorMessage))
            return false;
        return !scanSignature.empty() &&
            scanSignature == BuildScanSignature();
    }

    void BatchWatermarkJob::ScanFiles()
    {
        if (progress.running.load())
            return;

        std::vector<BatchFileItem> scanned;
        std::string message;
        jobError.clear();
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
                BuildImageExtensions(supportedFormats);
            if (extensions.empty())
            {
                message = _T("No image formats available.");
            }
            else
            {
                std::vector<std::string> files =
                    ScanDirectoryByExtensions(inputDir, extensions);
                std::sort(files.begin(), files.end());
                scanned.reserve(files.size());
                for (const auto& file : files)
                {
                    BatchFileItem item;
                    item.inFile = file;
                    item.outFile = BuildWatermarkOutputPath(file, outputDir,
                        settings.outputFormat);
                    scanned.push_back(item);
                }
                if (scanned.empty())
                    message = _T("No matching files found.");
            }
        }

        {
            std::lock_guard<std::mutex> lock(progress.resultMutex);
            items = std::move(scanned);
        }
        scanMessage = message;
        progress.Reset(static_cast<int>(items.size()));
        scanSignature = BuildScanSignature();
    }

    void BatchWatermarkJob::Start()
    {
        if (!CanStart())
            return;

        Join();
        jobError.clear();
        {
            std::lock_guard<std::mutex> lock(progress.resultMutex);
            for (auto& item : items)
            {
                item.proStatus = BATCH_STATUS_NONE;
                item.errorMessage.clear();
            }
        }
        progress.Reset(static_cast<int>(items.size()));

        Plugins::ImagePluginClient& client = Plugins::GetImagePluginClient();
        usePlugin = client.Initialize() && client.HasOp(IVP_OP_WATERMARK);
        if (!usePlugin)
            LOGI("batch watermark using CPU fallback");

        progress.running = true;
        progress.thread = std::thread(&BatchWatermarkJob::Run, this,
            settings);
    }

    void BatchWatermarkJob::Cancel()
    {
        progress.Cancel();
    }

    void BatchWatermarkJob::Join()
    {
        progress.Join();
    }

    bool BatchWatermarkJob::IsRunning() const
    {
        return progress.running.load();
    }

    void BatchWatermarkJob::Run(BatchWatermarkJob* job,
        BatchWatermarkSettings settings)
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

            int srcW = 0;
            int srcH = 0;
            int channels = 0;
            int srcFormat = Format::IMAGE_FORMAT_NONE;
            unsigned long fileSize = 0;
            if (Image::ImProbe(item.inFile, srcW, srcH, channels, srcFormat,
                fileSize) != 0)
            {
                srcFormat = Format::IMAGE_FORMAT_NONE;
            }
            if (!Format::IsNormalFormat(srcFormat) ||
                (srcW <= 0 && srcFormat != Format::IMAGE_FORMAT_NONE))
            {
                errorMessage = _T("Unsupported source format");
            }

            int errorCode = IMAGE_ERROR_OK;
            std::string readError;
            Image::Mat src;
            if (errorMessage.empty())
            {
                src = ReadSourceImage(item.inFile, srcFormat, 0, 0, 0,
                    errorCode, readError);
                if (src.Empty())
                {
                    errorMessage = readError.empty()
                        ? _T("Failed to read source image") : readError;
                }
            }

            Image::Mat rgba;
            if (errorMessage.empty())
            {
                if (!Format::IsNormalFormat(srcFormat))
                    srcFormat = Format::IMAGE_FORMAT_PNG;
                rgba = ConvertImageMat(src, Format::IMAGE_FORMAT_RGBA,
                    errorCode, readError);
                if (rgba.Empty())
                {
                    errorMessage = readError.empty()
                        ? _T("Failed to convert source image") : readError;
                }
            }

            const int outFormat = settings.outputFormat != 0
                ? settings.outputFormat
                : (Format::IsFormatWritable(srcFormat)
                    ? srcFormat : Format::IMAGE_FORMAT_PNG);
            const std::string outPath = BuildOutputPathForFormat(
                item.inFile, job->outputDir, settings.outputFormat,
                srcFormat);
            {
                std::lock_guard<std::mutex> lock(job->progress.resultMutex);
                item.outFile = outPath;
            }

            Image::Mat dst;
            if (errorMessage.empty())
            {
                if (job->usePlugin)
                {
                    dst = AllocatePluginTargetForOp(IVP_OP_WATERMARK, rgba.Cols(), rgba.Rows());
                }
                else
                {
                    dst = Image::Mat(rgba.Cols(), rgba.Rows(),
                        Format::IMAGE_FORMAT_RGBA);
                }
                if (dst.Empty())
                {
                    errorMessage = _T("Failed to allocate target image");
                }
            }
            if (errorMessage.empty())
            {
                if (job->usePlugin)
                {
                    Plugins::WatermarkParams params;
                    params.text = settings.text;
                    params.fontPixelHeight = settings.fontPixelHeight;
                    params.color[0] = settings.color[0];
                    params.color[1] = settings.color[1];
                    params.color[2] = settings.color[2];
                    params.opacity = settings.opacity;
                    params.centerX = settings.centerX;
                    params.centerY = settings.centerY;
                    params.height = settings.height;
                    params.rotationDegrees = settings.rotationDegrees;
                    params.tile = settings.tile != 0;
                    params.tileSpacing = settings.tileSpacing;
                    params.maxTextureMb = settings.maxTextureMb;

                    std::string pluginError;
                    if (!Plugins::GetImagePluginClient().Watermark(
                            rgba.Data(), rgba.Cols(), rgba.Rows(), dst.Data(),
                            params, pluginError))
                    {
                        errorMessage = pluginError.empty()
                            ? _T("Watermark failed") : pluginError;
                    }
                }
                else
                {
                    const std::size_t srcRowBytes =
                        static_cast<std::size_t>(rgba.Cols()) *
                        static_cast<std::size_t>(rgba.Channels());
                    const std::size_t srcBytes =
                        static_cast<std::size_t>(rgba.Step()) *
                        static_cast<std::size_t>(rgba.Rows() - 1) +
                        srcRowBytes;
                    const std::size_t dstRowBytes =
                        static_cast<std::size_t>(dst.Cols()) *
                        static_cast<std::size_t>(dst.Channels());
                    const std::size_t dstBytes =
                        static_cast<std::size_t>(dst.Step()) *
                        static_cast<std::size_t>(dst.Rows() - 1) +
                        dstRowBytes;

                    Image::ImageBuffer srcView = Image::ImageBuffer::Wrap(
                        rgba.Data(), srcBytes, rgba.Cols(), rgba.Rows(),
                        rgba.Channels(), static_cast<std::size_t>(rgba.Step()),
                        {}, rgba.Depth() == Image::CV_8U ? 8 : 16);
                    Image::ImageBuffer dstView = Image::ImageBuffer::Wrap(
                        dst.Data(), dstBytes, dst.Cols(), dst.Rows(),
                        dst.Channels(), static_cast<std::size_t>(dst.Step()),
                        {}, dst.Depth() == Image::CV_8U ? 8 : 16);

                    ImageProcess::WatermarkOptions options;
                    options.text = settings.text;
                    options.fontPixelHeight = settings.fontPixelHeight;
                    options.color[0] = settings.color[0];
                    options.color[1] = settings.color[1];
                    options.color[2] = settings.color[2];
                    options.opacity = settings.opacity;
                    options.centerX = settings.centerX;
                    options.centerY = settings.centerY;
                    options.height = settings.height;
                    options.rotationDegrees = settings.rotationDegrees;
                    options.tile = settings.tile != 0;
                    options.tileSpacing = settings.tileSpacing;

                    if (Image::ImWatermark(srcView, dstView, options) !=
                        IMAGE_ERROR_OK)
                    {
                        errorMessage = _T("Watermark failed");
                    }
                }
            }
            if (errorMessage.empty() &&
                !WriteImageFile(outPath, dst, outFormat, errorCode, readError))
            {
                errorMessage = readError.empty()
                    ? _T("Failed to write output image") : readError;
            }

            const bool success = errorMessage.empty();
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

            if (!success)
            {
                LOGE("batch watermark failed: %s (%s)",
                    item.inFile.c_str(), errorMessage.c_str());
            }

            job->progress.current = index + 1;
            job->progress.progress = total > 0
                ? ((index + 1) * 100) / total : 100;
        }

        job->progress.running = false;
    }

} // namespace Application
