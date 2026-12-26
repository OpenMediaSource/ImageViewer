#ifndef IMAGEVIEW_APP_AI_JOB_H
#define IMAGEVIEW_APP_AI_JOB_H

// Single-image AI worker: super-resolution and denoise through the imageai
// plugin.
//
// Tiling lives here, not in the plugin. One plugin invoke covers one tile, and
// the host owning the grid is what makes progress and cancellation work over the
// existing wire protocol: the worker stops sending tiles instead of asking a
// busy sandbox to abort mid-graph.
//
// Every tile carries a halo of *real* neighbour pixels (edge-replicated only at
// the image border) and tells the plugin the halo is already there (negative
// overlap), so the model never sees a synthesised edge in the middle of the
// picture. Only the interior of each result is pasted into the destination.

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "image.h"
#include "imageplugin/ai.h"
#include "imageplugin_client.h"
#include "job_base.h"

namespace Application
{
    constexpr const char* kAiSuffix = "_ai";

    using AiStatus = JobStatus;
    using AiResult = JobResult;

    struct AiSettings
    {
        std::string inputPath;
        // Empty output directory writes next to the source image.
        std::string outputDir;
        // 0 = encode with the source's own format.
        int outputFormat = 0;
        int opcode = IVP_OP_AI_SUPERRES;
        // Empty lets the plugin pick the first installed model for the op.
        std::string modelId;
        // 0 = the model's own factor (super-resolution only).
        int scale = 0;
        // Interior tile edge in source pixels. 0 defers to the model's
        // recommendation from the manifest, then to kDefaultAiTileSize.
        int tileSize = 0;
        // Halo taken from the neighbours on each side. Negative defers to the
        // model's receptive field; 0 means "no context", which is what a model
        // with a 1-pixel footprint needs.
        int overlap = -1;
        int backend = IVP_AI_BACKEND_AUTO;
        int precision = IVP_AI_PRECISION_AUTO;
        // 0 = let the plugin pick its own session budget.
        int maxVramMb = 0;
    };

    // Tile edge used when neither the request nor the model names one.
    constexpr int kDefaultAiTileSize = 256;

    // What the run has actually done so far. The plugin reports its own timings
    // through IVP_OP_QUERY_PERF; these are the host's numbers, which is what the
    // progress bar and the "is this model usable at this tile size" question need.
    struct AiTiming
    {
        int tilesDone = 0;
        int tilesTotal = 0;
        double averageTileMs = 0.0;
        double elapsedMs = 0.0;
    };

    // Pure helper (unit-testable).
    std::string BuildAiOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat);

    // Tile grid over a source image, in source pixels. The halo is not part of
    // the rect; the worker widens each rect with whatever context exists.
    struct AiTileRect
    {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
    };

    int AiTileCount(int width, int height, int tileSize);
    AiTileRect AiTileAt(int width, int height, int tileSize, int index);

    struct AiJob : ImageJobBase
    {
        AiJob() = default;
        ~AiJob()
        {
            Cancel();
            Join();
        }

        void Start(const AiSettings& settings, Image::Mat src, int srcFormat);
        AiTiming SnapshotTiming() const;

    private:
        AiSettings runSettings_;
        Image::Mat runSrc_;
        int runSrcFormat_ = 0;

        mutable std::mutex timingMutex_;
        AiTiming timing_;

        void Run() override;
        void ResetRunState() override
        {
            runSrc_ = Image::Mat();
            std::lock_guard<std::mutex> lock(timingMutex_);
            timing_ = AiTiming();
        }
    };

    // Model manifest cache for the panel.
    //
    // QueryAiModels() is an ordinary invoke: it may spawn the sandbox and talk to
    // it, so the UI thread must never call it. This runs the query on its own
    // worker and hands the panel the last snapshot plus the last error.
    class AiModelCatalog
    {
    public:
        AiModelCatalog() = default;
        ~AiModelCatalog();
        AiModelCatalog(const AiModelCatalog&) = delete;
        AiModelCatalog& operator=(const AiModelCatalog&) = delete;

        // No-op while a query is already in flight.
        void Refresh(bool includeUnavailable = true);
        bool Busy() const { return busy_.load(); }
        // Copy under the lock; `error` receives the last refresh failure.
        std::vector<Plugins::AiModelInfo> Snapshot(std::string& error) const;

    private:
        void Run(bool includeUnavailable);

        mutable std::mutex mutex_;
        std::thread thread_;
        std::atomic<bool> busy_{ false };
        std::vector<Plugins::AiModelInfo> models_;
        std::string error_;
    };

} // namespace Application

#endif // IMAGEVIEW_APP_AI_JOB_H
