#include "job_base.h"

#include <exception>
#include <utility>

#include "i18n.h"
#include "log.h"

namespace Application
{
    void ImageJobBase::Cancel()
    {
        cancel_ = true;
    }

    void ImageJobBase::Join()
    {
        if (thread_.joinable())
            thread_.join();
    }

    bool ImageJobBase::IsRunning() const
    {
        return running_.load();
    }

    JobResult ImageJobBase::SnapshotResult()
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        return result_;
    }

    bool ImageJobBase::Poll(JobResult& out)
    {
        if (!completed_.exchange(false))
            return false;
        Join();
        out = SnapshotResult();
        return true;
    }

    bool ImageJobBase::PrepareStart(JobResult fresh)
    {
        if (running_.load())
            return false;

        Join();

        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            fresh.status = JOB_STATUS_RUNNING;
            result_ = std::move(fresh);
        }

        cancel_ = false;
        completed_ = false;
        finished_ = false;
        running_ = true;
        return true;
    }

    void ImageJobBase::Launch()
    {
        try
        {
            thread_ = std::thread(&ImageJobBase::RunEntry, this);
        }
        catch (const std::exception& e)
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                std::string(_T("Failed to start worker: ")) + e.what());
            ResetRunState();
            running_ = false;
            completed_ = true;
        }
        catch (...)
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Failed to start worker"));
            ResetRunState();
            running_ = false;
            completed_ = true;
        }
    }

    void ImageJobBase::SetPhase(std::string key, int progress)
    {
        if (finished_.load())
            return;

        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.phaseKey = std::move(key);
        if (progress >= 0)
            result_.progress = progress;
    }

    void ImageJobBase::Finish(JobStatus status, std::string outputPath,
        std::string errorMessage, int srcW, int srcH, int dstW, int dstH,
        int srcFormat, int dstFormat, bool usedAnime4K, float peakNits)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        if (finished_.load())
            return;

        result_.status = status;
        result_.outputPath = std::move(outputPath);
        result_.errorMessage = std::move(errorMessage);
        result_.phaseKey.clear();
        result_.progress = status == JOB_STATUS_SUCCESS ? 100 : 0;
        result_.srcWidth = srcW;
        result_.srcHeight = srcH;
        result_.dstWidth = dstW;
        result_.dstHeight = dstH;
        result_.srcFormat = srcFormat;
        result_.dstFormat = dstFormat;
        result_.usedAnime4K = usedAnime4K;
        result_.peakNits = peakNits;
        finished_ = true;
    }

    bool ImageJobBase::Cancelled() const
    {
        return cancel_.load();
    }

    void ImageJobBase::RunEntry()
    {
        try
        {
            Run();
        }
        catch (const std::exception& e)
        {
            LOGE("job: unhandled exception: %s", e.what());
            Finish(JOB_STATUS_FAILED, std::string(),
                std::string(_T("Worker failed: ")) + e.what());
        }
        catch (...)
        {
            LOGE("job: unhandled unknown exception");
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Worker failed unexpectedly"));
        }

        if (!finished_.load())
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Worker finished without result"));
        }

        ResetRunState();
        running_ = false;
        completed_ = true;
    }

} // namespace Application
