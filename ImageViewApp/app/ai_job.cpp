// Single-image AI worker. See ai_job.h for why the grid lives here.

#include "ai_job.h"

#include "image_job.h"
#include "i18n.h"
#include "job_utils.h"

#include "imagedefines.h"
#include "imageformat.h"
#include "log.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <utility>
#include <vector>

namespace Application
{
    namespace
    {
        // Same ceiling as the scaling job: beyond this an upscale is not a
        // picture any more, and the destination would not fit in memory anyway.
        constexpr int kMaxAiDimension = kMaxScaleDimension;

        // 512 MB of RGBA8 is roughly 11k x 11k. Saying no here is better than
        // letting the allocation fail halfway through a long tiled pass.
        constexpr std::size_t kMaxAiOutputBytes =
            static_cast<std::size_t>(512) * 1024 * 1024;

        int ClampTileSize(int tileSize)
        {
            if (tileSize <= 0)
                return kDefaultAiTileSize;
            return std::clamp(tileSize, 64, 2048);
        }
    } // namespace

    std::string BuildAiOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat)
    {
        return BuildOutputPath(inputPath, outputDir, kAiSuffix,
            OutputExtension(inputPath, outputFormat));
    }

    int AiTileCount(int width, int height, int tileSize)
    {
        if (width <= 0 || height <= 0)
            return 0;
        const int size = ClampTileSize(tileSize);
        const int columns = (width + size - 1) / size;
        const int rows = (height + size - 1) / size;
        return columns * rows;
    }

    AiTileRect AiTileAt(int width, int height, int tileSize, int index)
    {
        AiTileRect rect;
        if (width <= 0 || height <= 0 || index < 0)
            return rect;
        const int size = ClampTileSize(tileSize);
        const int columns = (width + size - 1) / size;
        if (columns <= 0)
            return rect;
        const int column = index % columns;
        const int row = index / columns;
        const int x = column * size;
        const int y = row * size;
        if (x >= width || y >= height)
            return rect;
        rect.x = x;
        rect.y = y;
        rect.width = std::min(size, width - x);
        rect.height = std::min(size, height - y);
        return rect;
    }

    void AiJob::Start(const AiSettings& settings, Image::Mat src, int srcFormat)
    {
        if (IsRunning() || src.Empty())
            return;

        runSettings_ = settings;
        runSrc_ = std::move(src);
        runSrcFormat_ = srcFormat;

        JobResult fresh;
        fresh.phaseKey = "Preparing source...";
        fresh.progress = 2;
        fresh.outputPath = BuildAiOutputPath(settings.inputPath, settings.outputDir,
            settings.outputFormat != 0 ? settings.outputFormat : srcFormat);
        fresh.srcWidth = runSrc_.Cols();
        fresh.srcHeight = runSrc_.Rows();
        fresh.srcFormat = srcFormat;

        if (!PrepareStart(std::move(fresh)))
            return;
        Launch();
    }

    AiTiming AiJob::SnapshotTiming() const
    {
        std::lock_guard<std::mutex> lock(timingMutex_);
        return timing_;
    }

    void AiJob::Run()
    {
        const AiSettings settings = runSettings_;
        Image::Mat& src = runSrc_;
        const int srcFormat = runSrcFormat_;

        if (src.Empty() || srcFormat == 0)
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Source image is not available"), 0, 0, 0, 0, srcFormat, 0);
            return;
        }

        const int srcW = src.Cols();
        const int srcH = src.Rows();
        const int outFormat = settings.outputFormat != 0
            ? settings.outputFormat : srcFormat;
        const std::string outPath = BuildAiOutputPath(settings.inputPath,
            settings.outputDir, outFormat);

        // P0 runs on 8-bit sRGB only: converting a 16-bit source into RGBA8
        // would drop precision the user cannot see in the result, which is the
        // one failure mode a tiled pipeline must never hide.
        if (Format::IsHighBitDepthFormat(srcFormat))
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("AI operations require an 8-bit source image"),
                srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        Plugins::ImagePluginClient& client = Plugins::GetImagePluginClient();
        if (!client.Initialize())
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                client.LastError().empty()
                    ? _T("AI plugin unavailable") : client.LastError(),
                srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }
        if (!client.HasOp(settings.opcode))
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("The AI plugin does not support this operation"),
                srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        SetPhase("Preparing source...", 4);
        Image::Mat rgba = AllocatePluginTargetForOp(settings.opcode, srcW, srcH);
        int errorCode = IMAGE_ERROR_OK;
        std::string message;
        if (rgba.Empty() ||
            !ConvertImageMatInto(src, rgba, Format::IMAGE_FORMAT_RGBA, errorCode,
                message))
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                message.empty() ? _T("Failed to convert the source to RGBA8")
                                : message,
                srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(), _T("Cancelled"),
                srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        // Three facts about a run belong to the plugin, not to the request: the
        // upscale factor, the tile edge the model was trained for and its halo.
        // Ask the manifest once whenever any of them is deferred to it.
        const bool superRes = settings.opcode == IVP_OP_AI_SUPERRES;
        std::string modelId = settings.modelId;
        int scale = superRes ? settings.scale : 1;
        const bool needsManifest = (superRes && scale <= 0) ||
            settings.tileSize <= 0 || settings.overlap < 0;

        std::vector<Plugins::AiModelInfo> models;
        const Plugins::AiModelInfo* chosen = nullptr;
        if (needsManifest)
        {
            SetPhase("Reading model list...", 8);
            std::string manifestError;
            if (!client.QueryAiModels(models, manifestError,
                    IVP_CAP_BIT(settings.opcode), false))
            {
                Finish(JOB_STATUS_FAILED, std::string(),
                    manifestError.empty()
                        ? _T("Failed to read the AI model list") : manifestError,
                    srcW, srcH, 0, 0, srcFormat, outFormat);
                return;
            }

            for (const Plugins::AiModelInfo& model : models)
            {
                if (!model.usable)
                    continue;
                if (!modelId.empty() && model.id != modelId)
                    continue;
                chosen = &model;
                break;
            }
            if (chosen == nullptr)
            {
                Finish(JOB_STATUS_FAILED, std::string(),
                    modelId.empty()
                        ? _T("No installed AI model serves this operation")
                        : _T("The selected AI model is not available"),
                    srcW, srcH, 0, 0, srcFormat, outFormat);
                return;
            }
            if (modelId.empty())
                modelId = chosen->id;
        }
        if (superRes && scale <= 0)
        {
            scale = chosen != nullptr ? chosen->scale : 0;
            if (scale <= 0)
            {
                Finish(JOB_STATUS_FAILED, std::string(),
                    _T("The AI model does not declare an upscale factor"),
                    srcW, srcH, 0, 0, srcFormat, outFormat);
                return;
            }
        }
        if (scale < 1)
            scale = 1;

        const int dstW = srcW * scale;
        const int dstH = srcH * scale;
        if (dstW > kMaxAiDimension || dstH > kMaxAiDimension)
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("The upscaled result is too large"), srcW, srcH, 0, 0,
                srcFormat, outFormat);
            return;
        }
        if (static_cast<std::size_t>(dstW) * dstH * 4 > kMaxAiOutputBytes)
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("The upscaled result does not fit in memory"), srcW, srcH,
                0, 0, srcFormat, outFormat);
            return;
        }

        Image::Mat dst = AllocatePluginTargetForOp(settings.opcode, dstW, dstH);
        if (dst.Empty())
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Failed to allocate target image"), srcW, srcH, 0, 0,
                srcFormat, outFormat);
            return;
        }

        int tileSize = settings.tileSize;
        if (tileSize <= 0)
        {
            tileSize = chosen != nullptr && chosen->tileSize > 0
                ? static_cast<int>(chosen->tileSize) : kDefaultAiTileSize;
        }
        tileSize = ClampTileSize(tileSize);
        int halo = settings.overlap;
        if (halo < 0)
            halo = chosen != nullptr ? static_cast<int>(chosen->overlap) : 0;
        halo = std::clamp(halo, 0, tileSize / 2);
        const int totalTiles = AiTileCount(srcW, srcH, tileSize);
        const std::size_t dstStride = static_cast<std::size_t>(dstW) * 4;
        const std::size_t srcStride = static_cast<std::size_t>(srcW) * 4;

        Plugins::AiParams params;
        params.modelId = modelId;
        params.scale = settings.opcode == IVP_OP_AI_SUPERRES ? scale : 0;
        // Negative: the halo below is made of real pixels, so the plugin must
        // not pad the tile with a replication of its own edge.
        params.overlap = -1;
        params.backend = settings.backend;
        params.precision = settings.precision;
        params.maxVramMb = settings.maxVramMb;

        std::vector<unsigned char> tileInput;
        std::vector<unsigned char> tileOutput;

        {
            std::lock_guard<std::mutex> lock(timingMutex_);
            timing_ = AiTiming();
            timing_.tilesTotal = totalTiles;
        }
        const std::chrono::steady_clock::time_point runStart =
            std::chrono::steady_clock::now();
        double tileMsTotal = 0.0;
        int tilesDone = 0;

        for (int index = 0; index < totalTiles; ++index)
        {
            if (Cancelled())
            {
                Finish(JOB_STATUS_CANCELLED, std::string(), _T("Cancelled"),
                    srcW, srcH, dstW, dstH, srcFormat, outFormat);
                return;
            }

            const AiTileRect rect = AiTileAt(srcW, srcH, tileSize, index);
            if (rect.width <= 0 || rect.height <= 0)
                continue;

            const int hx0 = std::max(0, rect.x - halo);
            const int hy0 = std::max(0, rect.y - halo);
            const int hx1 = std::min(srcW, rect.x + rect.width + halo);
            const int hy1 = std::min(srcH, rect.y + rect.height + halo);
            const int tileW = hx1 - hx0;
            const int tileH = hy1 - hy0;

            tileInput.resize(static_cast<std::size_t>(tileW) * tileH * 4);
            const unsigned char* rgbaBase = static_cast<const unsigned char*>(rgba.Data());
            for (int row = 0; row < tileH; ++row)
            {
                std::memcpy(tileInput.data() + static_cast<std::size_t>(row) * tileW * 4,
                    rgbaBase + static_cast<std::size_t>(hy0 + row) * srcStride +
                        static_cast<std::size_t>(hx0) * 4,
                    static_cast<std::size_t>(tileW) * 4);
            }

            const int outW = tileW * scale;
            const int outH = tileH * scale;
            tileOutput.resize(static_cast<std::size_t>(outW) * outH * 4);

            std::string tileError;
            const std::chrono::steady_clock::time_point tileStart =
                std::chrono::steady_clock::now();
            const bool ran = settings.opcode == IVP_OP_AI_DENOISE
                ? client.AiDenoise(tileInput.data(), tileW, tileH,
                    tileOutput.data(), params, tileError)
                : client.AiSuperres(tileInput.data(), tileW, tileH,
                    tileOutput.data(), outW, outH, params, tileError);
            if (!ran)
            {
                // A cancel aborts the invoke in flight, so the failing call is
                // usually the cancellation itself rather than a broken model.
                if (Cancelled())
                {
                    Finish(JOB_STATUS_CANCELLED, std::string(), _T("Cancelled"),
                        srcW, srcH, dstW, dstH, srcFormat, outFormat);
                    return;
                }
                Finish(JOB_STATUS_FAILED, outPath,
                    tileError.empty() ? _T("AI inference failed") : tileError,
                    srcW, srcH, 0, 0, srcFormat, outFormat);
                LOGE("ai: tile %d/%d failed: %s", index + 1, totalTiles,
                    tileError.c_str());
                return;
            }
            tileMsTotal += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - tileStart).count();
            ++tilesDone;
            {
                std::lock_guard<std::mutex> lock(timingMutex_);
                timing_.tilesDone = tilesDone;
                timing_.averageTileMs = tileMsTotal / tilesDone;
                timing_.elapsedMs = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - runStart).count();
            }

            // Paste only the interior: the halo is there to give the model
            // context, not to be written into the result.
            const int interiorX = (rect.x - hx0) * scale;
            const int interiorY = (rect.y - hy0) * scale;
            const std::size_t interiorW = static_cast<std::size_t>(rect.width) * scale;
            unsigned char* dstBase = static_cast<unsigned char*>(dst.Data());
            for (int row = 0; row < rect.height * scale; ++row)
            {
                std::memcpy(dstBase +
                        static_cast<std::size_t>(rect.y * scale + row) * dstStride +
                        static_cast<std::size_t>(rect.x * scale) * 4,
                    tileOutput.data() +
                        static_cast<std::size_t>(interiorY + row) * outW * 4 +
                        static_cast<std::size_t>(interiorX) * 4,
                    interiorW * 4);
            }

            SetPhase("Running AI...", 8 + (86 * (index + 1)) / totalTiles);
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(), _T("Cancelled"),
                srcW, srcH, dstW, dstH, srcFormat, outFormat);
            return;
        }

        Image::Mat output = dst;
        if (outFormat != Format::IMAGE_FORMAT_RGBA)
        {
            SetPhase("Converting output...", 92);
            errorCode = IMAGE_ERROR_OK;
            message.clear();
            output = ConvertImageMat(dst, outFormat, errorCode, message);
            if (output.Empty())
            {
                Finish(JOB_STATUS_FAILED, outPath,
                    message.empty() ? _T("Failed to convert the AI result")
                                    : message,
                    srcW, srcH, dstW, dstH, srcFormat, outFormat);
                return;
            }
        }

        SetPhase("Writing output...", 96);
        errorCode = IMAGE_ERROR_OK;
        message.clear();
        if (!WriteImageFile(outPath, output, outFormat, errorCode, message))
        {
            Finish(JOB_STATUS_FAILED, outPath,
                message.empty() ? _T("Failed to write output image") : message,
                srcW, srcH, dstW, dstH, srcFormat, outFormat);
            LOGE("ai: write failed %s (%d %s)", outPath.c_str(), errorCode,
                message.c_str());
            return;
        }

        Finish(JOB_STATUS_SUCCESS, outPath, std::string(), srcW, srcH, dstW,
            dstH, srcFormat, outFormat);
        LOGI("ai: %s %dx%d op %u model %s scale %d -> %s", settings.inputPath.c_str(),
            srcW, srcH, settings.opcode, modelId.c_str(), scale, outPath.c_str());
    }

    AiModelCatalog::~AiModelCatalog()
    {
        if (thread_.joinable())
            thread_.join();
    }

    void AiModelCatalog::Refresh(bool includeUnavailable)
    {
        if (busy_.exchange(true))
            return;
        if (thread_.joinable())
            thread_.join();
        thread_ = std::thread(&AiModelCatalog::Run, this, includeUnavailable);
    }

    void AiModelCatalog::Run(bool includeUnavailable)
    {
        std::vector<Plugins::AiModelInfo> models;
        std::string error;
        Plugins::ImagePluginClient& client = Plugins::GetImagePluginClient();
        if (!client.Initialize())
        {
            error = client.LastError().empty()
                ? std::string("AI plugin unavailable") : client.LastError();
        }
        else if (!client.QueryAiModels(models, error, 0, includeUnavailable))
        {
            if (error.empty())
                error = "failed to read the AI model list";
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);
            models_ = std::move(models);
            error_ = std::move(error);
        }
        busy_.store(false);
    }

    std::vector<Plugins::AiModelInfo> AiModelCatalog::Snapshot(std::string& error) const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        error = error_;
        return models_;
    }

} // namespace Application
