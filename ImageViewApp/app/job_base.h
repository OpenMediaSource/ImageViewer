#ifndef IMAGEVIEW_APP_JOB_BASE_H
#define IMAGEVIEW_APP_JOB_BASE_H

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace Application
{
    enum JobStatus
    {
        JOB_STATUS_IDLE = 0,
        JOB_STATUS_RUNNING = 1,
        JOB_STATUS_SUCCESS = 2,
        JOB_STATUS_FAILED = 3,
        JOB_STATUS_CANCELLED = 4
    };

    struct JobResult
    {
        JobStatus status = JOB_STATUS_IDLE;
        std::string outputPath;
        std::string errorMessage;
        std::string phaseKey;
        int progress = 0;
        int srcWidth = 0;
        int srcHeight = 0;
        int dstWidth = 0;
        int dstHeight = 0;
        int srcFormat = 0;
        int dstFormat = 0;
        bool usedAnime4K = false;
        float peakNits = 0.0f;
    };

    class ImageJobBase
    {
    public:
        ImageJobBase(const ImageJobBase&) = delete;
        ImageJobBase& operator=(const ImageJobBase&) = delete;

        void Cancel();
        void Join();
        bool IsRunning() const;

        JobResult SnapshotResult();
        bool Poll(JobResult& out);

    protected:
        ImageJobBase() = default;
        ~ImageJobBase()
        {
            Cancel();
            Join();
        }

        bool PrepareStart(JobResult fresh);
        void Launch();
        virtual void Run() = 0;
        virtual void ResetRunState() {}

        void SetPhase(std::string key, int progress = -1);
        void Finish(JobStatus status, std::string outputPath,
            std::string errorMessage,
            int srcW = 0, int srcH = 0, int dstW = 0, int dstH = 0,
            int srcFormat = 0, int dstFormat = 0,
            bool usedAnime4K = false, float peakNits = 0.0f);
        bool Cancelled() const;

    private:
        void RunEntry();

        std::mutex resultMutex_;
        JobResult result_;
        std::atomic<bool> running_{ false };
        std::atomic<bool> cancel_{ false };
        std::atomic<bool> completed_{ false };
        std::atomic<bool> finished_{ false };
        std::thread thread_;
    };

} // namespace Application

#endif // IMAGEVIEW_APP_JOB_BASE_H
