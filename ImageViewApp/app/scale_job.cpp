// Single-image scale worker for the viewer's image window.

#include "scale_job.h"

#include "image_job.h"
#include "i18n.h"
#include "job_utils.h"

#include "imagedefines.h"
#include "imageformat.h"
#include "log.h"

namespace Application
{
    namespace
    {
        const ScaleFactor* FindScaleFactor(int factorNum, int factorDen)
        {
            for (int i = 0; i < kScaleFactorCount; ++i)
            {
                if (kScaleFactors[i].num == factorNum
                    && kScaleFactors[i].den == factorDen)
                {
                    return &kScaleFactors[i];
                }
            }
            return nullptr;
        }

        std::string ResolveScaleOutputPath(const ScaleSettings& settings,
            int srcFormat)
        {
            if (!settings.outputPath.empty())
                return settings.outputPath;

            const int outFormat = settings.outputFormat != 0
                ? settings.outputFormat : srcFormat;
            const ScaleFactor* factor =
                FindScaleFactor(settings.factorNum, settings.factorDen);
            const char* suffix = factor != nullptr ? factor->suffix : "_scaled";
            return BuildImageScaleOutputPath(settings.inputPath,
                settings.outputDir, outFormat, suffix);
        }
    }

    bool ComputeScaleTargetSize(int srcWidth, int srcHeight,
        int factorNum, int factorDen, int& dstWidth, int& dstHeight)
    {
        dstWidth = 0;
        dstHeight = 0;
        if (srcWidth <= 0 || srcHeight <= 0
            || factorNum <= 0 || factorDen <= 0)
            return false;

        const long long dstW64 = (static_cast<long long>(srcWidth)
            * factorNum + factorDen / 2) / factorDen;
        const long long dstH64 = (static_cast<long long>(srcHeight)
            * factorNum + factorDen / 2) / factorDen;
        if (dstW64 > kMaxScaleDimension || dstH64 > kMaxScaleDimension)
            return false;

        dstWidth = static_cast<int>(dstW64 > 1 ? dstW64 : 1);
        dstHeight = static_cast<int>(dstH64 > 1 ? dstH64 : 1);
        return true;
    }

    ScaleResult ScaleJob::SnapshotResult()
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        ScaleResult copy = result_;
        if (running_.load())
            copy.status = SCALE_STATUS_RUNNING;
        return copy;
    }

    void ScaleJob::SetPhase(const std::string& key, int progress)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.phaseKey = key;
        result_.progress = progress;
    }

    void ScaleJob::Finish(ScaleStatus status, std::string outputPath,
        std::string errorMessage, int srcW, int srcH, int dstW, int dstH,
        int srcFormat, int dstFormat)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.status = status;
        result_.outputPath = std::move(outputPath);
        result_.errorMessage = std::move(errorMessage);
        result_.phaseKey.clear();
        result_.progress = status == SCALE_STATUS_SUCCESS ? 100 : 0;
        result_.srcWidth = srcW;
        result_.srcHeight = srcH;
        result_.dstWidth = dstW;
        result_.dstHeight = dstH;
        result_.srcFormat = srcFormat;
        result_.dstFormat = dstFormat;
    }

    void ScaleJob::Start(const ScaleSettings& settings, Image::Mat src,
        int srcFormat)
    {
        if (running_.load() || src.Empty())
            return;
        Join();
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            ScaleResult fresh;
            fresh.status = SCALE_STATUS_RUNNING;
            fresh.phaseKey = "Scaling...";
            fresh.progress = 5;
            fresh.outputPath = ResolveScaleOutputPath(settings, srcFormat);
            fresh.srcWidth = src.Cols();
            fresh.srcHeight = src.Rows();
            fresh.srcFormat = srcFormat;
            result_ = fresh;
        }
        cancel_ = false;
        completed_ = false;
        running_ = true;
        thread_ = std::thread(&ScaleJob::Run, this, settings, src,
            srcFormat);
    }

    void ScaleJob::Cancel()
    {
        cancel_ = true;
    }

    void ScaleJob::Join()
    {
        if (thread_.joinable())
            thread_.join();
    }

    bool ScaleJob::IsRunning() const
    {
        return running_.load();
    }

    bool ScaleJob::Poll(ScaleResult& out)
    {
        if (!completed_.exchange(false))
            return false;
        Join();
        out = SnapshotResult();
        return true;
    }

    void ScaleJob::Run(ScaleJob* job, ScaleSettings settings,
        Image::Mat src, int srcFormat)
    {
        if (src.Empty() || srcFormat == 0)
        {
            job->Finish(SCALE_STATUS_FAILED, std::string(),
                _T("Source image is not available"), 0, 0, 0, 0, srcFormat, 0);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        const int srcW = src.Cols();
        const int srcH = src.Rows();
        const int outFormat = settings.outputFormat != 0
            ? settings.outputFormat : srcFormat;
        const std::string outPath = ResolveScaleOutputPath(settings, srcFormat);

        if (job->cancel_.load())
        {
            job->Finish(SCALE_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, srcFormat, outFormat);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        job->SetPhase("Converting to RGBA...", 20);
        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        Image::Mat rgba = ConvertImageMat(src, Format::IMAGE_FORMAT_RGBA,
            errorCode, errorMessage);
        if (rgba.Empty())
        {
            job->Finish(SCALE_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to convert source image") : errorMessage,
                srcW, srcH, 0, 0, srcFormat, outFormat);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        int dstW = 0;
        int dstH = 0;
        if (!ComputeScaleTargetSize(srcW, srcH, settings.factorNum,
            settings.factorDen, dstW, dstH))
        {
            job->Finish(SCALE_STATUS_FAILED, outPath,
                _T("Output size exceeds the limit"), srcW, srcH, 0, 0,
                srcFormat, outFormat);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        if (job->cancel_.load())
        {
            job->Finish(SCALE_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, dstW, dstH, srcFormat,
                outFormat);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        // Public API only: Image::ImScale picks its GPU or CPU path
        // internally and falls back to CPU bicubic on GPU failure.
        job->SetPhase("Scaling...", 45);
        Image::Mat output(dstW, dstH,
            static_cast<Format::ImgFormat>(Format::IMAGE_FORMAT_RGBA));
        if (output.Empty()
            || Image::ImScale(srcW, srcH, rgba.Data(), dstW, dstH,
                Format::IMAGE_FORMAT_RGBA, output.Data()) != 0)
        {
            output = Image::Mat();
        }
        if (output.Empty())
        {
            job->Finish(SCALE_STATUS_FAILED, outPath,
                _T("Image scaling failed"), srcW, srcH, dstW, dstH,
                srcFormat, outFormat);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        if (job->cancel_.load())
        {
            job->Finish(SCALE_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, dstW, dstH, srcFormat,
                outFormat);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        Image::Mat finalOutput = output;
        if (outFormat != Format::IMAGE_FORMAT_RGBA)
        {
            job->SetPhase("Converting output...", 75);
            finalOutput = ConvertImageMat(output, outFormat, errorCode,
                errorMessage);
            if (finalOutput.Empty())
            {
                job->Finish(SCALE_STATUS_FAILED, outPath,
                    errorMessage.empty()
                        ? _T("Failed to convert scaled image")
                        : errorMessage,
                    srcW, srcH, dstW, dstH, srcFormat, outFormat);
                job->running_ = false;
                job->completed_ = true;
                return;
            }
        }

        if (job->cancel_.load())
        {
            job->Finish(SCALE_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, dstW, dstH, srcFormat,
                outFormat);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        job->SetPhase("Writing output...", 90);
        errorCode = IMAGE_ERROR_OK;
        errorMessage.clear();
        if (!WriteImageFile(outPath, finalOutput, outFormat, errorCode,
            errorMessage))
        {
            job->Finish(SCALE_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to write output image") : errorMessage,
                srcW, srcH, dstW, dstH, srcFormat, outFormat);
            LOGE("scale: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        job->Finish(SCALE_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, dstW, dstH, srcFormat, outFormat);
        LOGI("scale: %s %dx%d x%d/%d -> %s",
            settings.inputPath.c_str(), srcW, srcH, settings.factorNum,
            settings.factorDen, outPath.c_str());
        job->running_ = false;
        job->completed_ = true;
    }

} // namespace Application
