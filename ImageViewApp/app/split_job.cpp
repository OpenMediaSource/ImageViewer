// Native multi-frame split job. No ImGui / OpenGL code belongs here.

#include "split_job.h"

#include "app.h"          // IsDirectoryPath
#include "i18n.h"
#include "job_utils.h"

#include "imageformat.h"
#include "imageutils.h"
#include "log.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <set>
#include <utility>

namespace Application
{
    namespace
    {
        std::string SourceDir(const std::string& path)
        {
            const size_t pos = path.find_last_of("/\\");
            if (pos == std::string::npos)
                return std::string(".");
            if (pos == 0)
                return path.substr(0, 1);
            return path.substr(0, pos);
        }

        void SetItemResult(SplitJob* job, int index, int status,
            const std::string& message)
        {
            std::lock_guard<std::mutex> lock(job->progress.resultMutex);
            job->items[index].status = status;
            job->items[index].message = message;
        }

        bool CopyFrameRange(std::ifstream& in, const std::string& outPath,
            std::uint64_t offset, std::uint64_t bytes, std::string& error)
        {
            constexpr std::size_t kChunkSize = 1024 * 1024;
            std::vector<char> buffer(
                static_cast<std::size_t>(std::min<std::uint64_t>(bytes,
                    kChunkSize)));

            in.clear();
            in.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
            if (!in)
            {
                error = _T("Frame offset is outside the file.");
                return false;
            }

            std::ofstream out(outPath, std::ios::binary | std::ios::trunc);
            if (!out)
            {
                error = _T("Failed to create the output file.");
                return false;
            }

            std::uint64_t remaining = bytes;
            while (remaining > 0)
            {
                const std::size_t chunk = static_cast<std::size_t>(
                    std::min<std::uint64_t>(remaining, buffer.size()));
                in.read(buffer.data(), static_cast<std::streamsize>(chunk));
                if (in.gcount() != static_cast<std::streamsize>(chunk))
                {
                    error = _T("Truncated source frame.");
                    return false;
                }
                out.write(buffer.data(), static_cast<std::streamsize>(chunk));
                if (!out)
                {
                    error = _T("Failed to write the output file.");
                    return false;
                }
                remaining -= chunk;
            }
            out.close();
            if (!out)
            {
                error = _T("Failed to write the output file.");
                return false;
            }
            return true;
        }
    } // namespace

    std::string SplitJob::BuildSignature(const std::string& inputPath,
        int format, int width, int height, unsigned long fileSize,
        const SplitSettings& settings)
    {
        std::string signature = inputPath;
        signature += '\n';
        signature += std::to_string(format);
        signature += 'x';
        signature += std::to_string(width);
        signature += 'x';
        signature += std::to_string(height);
        signature += 'x';
        signature += std::to_string(fileSize);
        signature += '\n';
        signature += settings.outputDir;
        signature += '\n';
        signature += settings.nameTemplate;
        signature += '\n';
        signature += std::to_string(settings.startIndex);
        signature += 'x';
        signature += std::to_string(settings.numberWidth);
        return signature;
    }

    void SplitJob::BuildPlan(const std::string& inputPathValue, int formatValue,
        int widthValue, int heightValue, unsigned long fileSizeValue)
    {
        if (IsRunning())
            return;

        inputPath = inputPathValue;
        format = formatValue;
        width = widthValue;
        height = heightValue;
        fileSize = fileSizeValue;

        items.clear();
        planValid = false;
        planMessage.clear();
        frameCount = 0;
        frameBytes = 0;

        extension = SourceExtension(inputPath);
        if (extension.empty())
            extension = FormatExtension(format);
        if (extension.empty())
            extension = "bin";

        // An empty output directory means "next to the source file". Do not
        // mutate settings here: the signature must stay stable across frames.
        const std::string outputDir = settings.outputDir.empty()
            ? SourceDir(inputPath) : settings.outputDir;

        planSignature = BuildSignature(inputPath, format, width, height,
            fileSize, settings);

        auto fail = [this](const char* message) {
            planMessage = message;
            progress.Reset(0);
        };

        if (inputPath.empty())
        {
            fail(_T("No source image."));
            return;
        }
        if (Format::IsNormalFormat(format))
        {
            fail(_T("Only native multi-frame formats can be split."));
            return;
        }
        if (width <= 0 || height <= 0)
        {
            fail(_T("Set width and height to view this native format."));
            return;
        }

        frameBytes = Format::CalculateImageSize(
            static_cast<unsigned int>(width),
            static_cast<unsigned int>(height), format);
        if (frameBytes == 0)
        {
            fail(_T("Unsupported size for the selected format."));
            return;
        }
        if (fileSize == 0 || (fileSize % frameBytes) != 0)
        {
            fail(_T("File size is not a multiple of one frame."));
            return;
        }

        unsigned long frames = fileSize / frameBytes;
        if (frames > 0x7fffffffUL)
            frames = 0x7fffffffUL;
        frameCount = static_cast<int>(frames);
        if (frameCount <= 1)
        {
            // The split operation only makes sense for multi-frame files.
            fail(_T("Single-frame files are not supported."));
            return;
        }

        if (!IsDirectoryPath(outputDir))
        {
            fail(_T("Output directory does not exist."));
            return;
        }

        const std::string stem = PathStem(inputPath);
        const std::string normalizedInput = NormalizePathForCompare(inputPath);
        std::set<std::string> seen;
        std::vector<SplitFrameItem> planned;
        planned.reserve(static_cast<std::size_t>(frameCount));

        for (int i = 0; i < frameCount; ++i)
        {
            const std::string base = ExpandRenameTemplate(
                settings.nameTemplate, stem, settings.startIndex + i,
                settings.numberWidth);
            const std::string name = base + "." + extension;
            if (ValidateRenameFileName(name) != RENAME_NAME_OK)
            {
                fail(_T("Invalid output file name."));
                return;
            }

            SplitFrameItem item;
            item.index = i;
            item.outFile = JoinDir(outputDir, name);

            const std::string normalizedOut =
                NormalizePathForCompare(item.outFile);
            if (normalizedOut == normalizedInput)
            {
                fail(_T("Output path matches the source image."));
                return;
            }
            if (!seen.insert(normalizedOut).second)
            {
                fail(_T("Naming template produces duplicate file names."));
                return;
            }
            planned.push_back(std::move(item));
        }

        items = std::move(planned);
        planValid = true;
        progress.Reset(static_cast<int>(items.size()));
        skippedCount.store(0);
    }

    bool SplitJob::CanStart() const
    {
        const std::string outputDir = settings.outputDir.empty()
            ? SourceDir(inputPath) : settings.outputDir;
        return planValid && !items.empty() && !IsRunning()
            && IsDirectoryPath(outputDir);
    }

    void SplitJob::Start()
    {
        if (!CanStart())
            return;

        Join();
        {
            std::lock_guard<std::mutex> lock(progress.resultMutex);
            for (auto& item : items)
            {
                item.status = SPLIT_STATUS_NONE;
                item.message.clear();
            }
        }
        progress.Reset(static_cast<int>(items.size()));
        skippedCount.store(0);
        progress.running = true;
        progress.thread = std::thread(&SplitJob::Run, this);
    }

    void SplitJob::Cancel()
    {
        progress.Cancel();
    }

    void SplitJob::Join()
    {
        progress.Join();
    }

    bool SplitJob::IsRunning() const
    {
        return progress.running.load();
    }

    void SplitJob::Run(SplitJob* job)
    {
        const int total = static_cast<int>(job->items.size());
        LOGI("native split start: %s, %d frames x %u bytes",
            job->inputPath.c_str(), total, job->frameBytes);

        std::ifstream in(job->inputPath, std::ios::binary);
        if (!in)
        {
            {
                std::lock_guard<std::mutex> lock(job->progress.resultMutex);
                for (auto& item : job->items)
                {
                    item.status = SPLIT_STATUS_FAILED;
                    item.message = _T("Failed to open the source file.");
                }
            }
            job->progress.failCount = total;
            job->progress.current = total;
            job->progress.progress = 100;
            job->progress.running = false;
            return;
        }

        const bool skipExisting = job->settings.skipExisting;
        for (int index = 0; index < total; ++index)
        {
            if (!job->progress.running.load())
                break;

            const SplitFrameItem& item = job->items[index];

            if (skipExisting && ImageUtils::GetFileSize(item.outFile) >= 0)
            {
                SetItemResult(job, index, SPLIT_STATUS_SKIPPED,
                    _T("Skipped (file already exists)."));
                job->skippedCount++;
            }
            else
            {
                const std::uint64_t offset =
                    static_cast<std::uint64_t>(index) * job->frameBytes;
                std::string error;
                if (CopyFrameRange(in, item.outFile, offset,
                        job->frameBytes, error))
                {
                    SetItemResult(job, index, SPLIT_STATUS_SUCCESS,
                        std::string());
                    job->progress.successCount++;
                }
                else
                {
                    SetItemResult(job, index, SPLIT_STATUS_FAILED, error);
                    job->progress.failCount++;
                    LOGE("native split failed: %s (%s)",
                        item.outFile.c_str(), error.c_str());
                }
            }

            job->progress.current = index + 1;
            job->progress.progress = total > 0
                ? ((index + 1) * 100) / total : 100;
        }

        job->progress.running = false;
        LOGI("native split done: %d ok, %d failed, %d skipped",
            job->progress.successCount.load(), job->progress.failCount.load(),
            job->skippedCount.load());
    }

} // namespace Application
