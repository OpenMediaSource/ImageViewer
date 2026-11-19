// Batch rename planning and worker.
//
// The UI thread owns scanning/preview state. The worker only mutates item
// result fields under BatchProgress::resultMutex and performs filesystem
// operations without holding the lock.

#include "rename_job.h"

#include "app.h"
#include "i18n.h"
#include "job_utils.h"

#include "imageformat.h"
#include "imageutils.h"
#include "log.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace Application
{
    namespace
    {
        bool RenamePathExists(const std::string& path)
        {
#ifdef _WIN32
            const DWORD attrs = GetFileAttributesA(path.c_str());
            return attrs != INVALID_FILE_ATTRIBUTES;
#else
            struct stat st;
            return lstat(path.c_str(), &st) == 0;
#endif
        }

        bool RenameIsHiddenName(const std::string& fileName)
        {
            return fileName.size() > 1 && fileName[0] == '.';
        }

        bool RenameIsCandidateFile(const std::string& path)
        {
            const std::string fileName = ImageUtils::GetFileName(path);
            if (fileName.empty() || RenameIsHiddenName(fileName))
                return false;
            if (fileName.rfind(".ivrename_tmp_", 0) == 0)
                return false;
#ifdef _WIN32
            const DWORD attrs = GetFileAttributesA(path.c_str());
            if (attrs == INVALID_FILE_ATTRIBUTES)
                return false;
            if (attrs & (FILE_ATTRIBUTE_DIRECTORY
                | FILE_ATTRIBUTE_HIDDEN
                | FILE_ATTRIBUTE_SYSTEM
                | FILE_ATTRIBUTE_REPARSE_POINT))
                return false;
            return true;
#else
            struct stat st;
            if (lstat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode))
                return false;
            return true;
#endif
        }

        std::string RenameDirectoryOf(const std::string& path)
        {
            const size_t slash = path.find_last_of("/\\");
            if (slash == std::string::npos)
                return std::string();
            if (slash == 0)
                return path.substr(0, 1);
            return path.substr(0, slash);
        }

        bool RenamePathTooLong(const std::string& path)
        {
#ifdef _WIN32
            return path.size() >= MAX_PATH;
#else
            return path.size() > 4095;
#endif
        }

        std::string RenameMakeTempPath(const std::string& sourcePath)
        {
            static std::atomic<unsigned long long> counter{ 0 };
            const unsigned long long tick =
                static_cast<unsigned long long>(
                    std::chrono::steady_clock::now().time_since_epoch().count());
            for (;;)
            {
                const unsigned long long value = ++counter;
                const std::string name = ".ivrename_tmp_"
                    + std::to_string(tick) + "_" + std::to_string(value);
                const std::string candidate =
                    JoinDir(RenameDirectoryOf(sourcePath), name);
                if (!RenamePathExists(candidate))
                    return candidate;
            }
        }

        bool RenameNoReplace(const std::string& from, const std::string& to,
            std::string& errorMessage)
        {
            if (!RenamePathExists(from))
            {
                errorMessage = _T("Source file no longer exists.");
                return false;
            }
#ifdef _WIN32
            if (!MoveFileExA(from.c_str(), to.c_str(), 0))
            {
                errorMessage = _T("Failed to rename file.");
                return false;
            }
            return true;
#else
            if (RenamePathExists(to))
            {
                errorMessage = _T("Target already exists.");
                return false;
            }
            if (std::rename(from.c_str(), to.c_str()) != 0)
            {
                errorMessage = _T("Failed to rename file.");
                return false;
            }
            return true;
#endif
        }

        const char* RenameNameErrorMessage(RenameNameError error)
        {
            switch (error)
            {
            case RENAME_NAME_EMPTY:
                return _T("Name template produced an empty name.");
            case RENAME_NAME_INVALID_CHAR:
                return _T("Invalid file name: illegal character.");
            case RENAME_NAME_TRAILING_DOT_OR_SPACE:
                return _T("Invalid file name: trailing dot or space.");
            case RENAME_NAME_RESERVED:
                return _T("Invalid file name: reserved name.");
            case RENAME_NAME_TOO_LONG:
                return _T("Invalid file name: too long.");
            default:
                return "";
            }
        }
    }

    std::vector<std::string> BatchRenameJob::BuildImageExtensions() const
    {
        std::vector<std::string> extensions;
        for (int format : imageFormats)
        {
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
                    extensions.push_back(extension);
            }
        }
        std::sort(extensions.begin(), extensions.end());
        return extensions;
    }

    std::string BatchRenameJob::BuildScanSignature() const
    {
        std::string signature = settings.inputDir;
        signature += '\n';
        signature += std::to_string(settings.filterMode);
        if (settings.filterMode == RENAME_FILTER_IMAGES)
        {
            for (const std::string& extension : BuildImageExtensions())
            {
                signature += '\n';
                signature += extension;
            }
        }
        return signature;
    }

    std::string BatchRenameJob::BuildPreviewSignature() const
    {
        std::string signature = scanSignature;
        signature += '\n';
        signature += settings.nameTemplate;
        signature += '\n';
        signature += std::to_string(settings.startIndex);
        signature += '\n';
        signature += std::to_string(settings.numberWidth);
        signature += '\n';
        signature += std::to_string(settings.conflictPolicy);
        return signature;
    }

    int BatchRenameJob::CountPreviewStatus(int status) const
    {
        int count = 0;
        for (const RenameFileItem& item : items)
        {
            if (item.previewStatus == status)
                ++count;
        }
        return count;
    }

    int BatchRenameJob::CountActionable() const
    {
        return CountPreviewStatus(RENAME_PREVIEW_READY);
    }

    bool BatchRenameJob::CanStart() const
    {
        if (progress.running.load() || items.empty())
            return false;
        if (scanSignature.empty() || scanSignature != BuildScanSignature())
            return false;
        if (previewSignature != BuildPreviewSignature())
            return false;
        if (CountPreviewStatus(RENAME_PREVIEW_INVALID) > 0)
            return false;
        return CountActionable() > 0;
    }

    void BatchRenameJob::EnsurePreview()
    {
        if (progress.running.load() || scanSignature.empty())
            return;
        // Do not preview old items against a changed source filter/directory;
        // mixing old paths with new settings produces misleading targets.
        if (scanSignature != BuildScanSignature())
            return;
        if (previewSignature == BuildPreviewSignature())
            return;
        RebuildPreview();
    }

    void BatchRenameJob::ScanFiles()
    {
        if (progress.running.load())
            return;
        // A previous worker may have published running=false but not fully
        // returned yet. Join before replacing the item list.
        Join();

        std::vector<RenameFileItem> scanned;
        std::string message;
        if (!IsDirectoryPath(settings.inputDir))
        {
            message = _T("Input directory does not exist.");
        }
        else
        {
            std::vector<std::string> extensions;
            if (settings.filterMode == RENAME_FILTER_IMAGES)
                extensions = BuildImageExtensions();

            if (settings.filterMode == RENAME_FILTER_IMAGES
                && extensions.empty())
            {
                message = _T("No image formats available.");
            }
            else
            {
                std::vector<std::string> files =
                    ScanDirectoryByExtensions(settings.inputDir, extensions);
                files.erase(std::remove_if(files.begin(), files.end(),
                    [](const std::string& file) {
                        return !RenameIsCandidateFile(file);
                    }), files.end());
                std::sort(files.begin(), files.end(),
                    [](const std::string& left, const std::string& right) {
                        const std::string leftName =
                            NormalizePathForCompare(
                                ImageUtils::GetFileName(left));
                        const std::string rightName =
                            NormalizePathForCompare(
                                ImageUtils::GetFileName(right));
                        if (leftName != rightName)
                            return leftName < rightName;
                        return left < right;
                    });

                scanned.reserve(files.size());
                for (const std::string& file : files)
                {
                    RenameFileItem item;
                    item.inFile = file;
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
        RebuildPreview();
    }

    void BatchRenameJob::RebuildPreview()
    {
        if (progress.running.load())
            return;

        settings.startIndex = std::max(0, settings.startIndex);
        settings.numberWidth = std::max(1, std::min(12, settings.numberWidth));

        const int count = static_cast<int>(items.size());
        std::vector<std::string> sourceNorm(count);
        std::vector<std::string> targetNorm(count);
        std::vector<std::string> targetName(count);
        std::vector<std::string> fileName(count);
        std::vector<bool> moving(count, false);
        std::unordered_set<std::string> sourceSet;
        std::unordered_map<std::string, int> sourceOwner;

        for (int i = 0; i < count; ++i)
        {
            RenameFileItem& item = items[i];
            item.outFile.clear();
            item.tempFile.clear();
            item.previewStatus = RENAME_PREVIEW_READY;
            item.previewMessage.clear();
            item.runStatus = RENAME_RUN_PENDING;
            item.errorMessage.clear();

            fileName[i] = ImageUtils::GetFileName(item.inFile);
            sourceNorm[i] = NormalizePathForCompare(item.inFile);
            sourceSet.insert(sourceNorm[i]);
            sourceOwner[sourceNorm[i]] = i;
        }

        for (int i = 0; i < count; ++i)
        {
            RenameFileItem& item = items[i];
            if (!RenamePathExists(item.inFile)
                || IsDirectoryPath(item.inFile))
            {
                item.previewStatus = RENAME_PREVIEW_INVALID;
                item.previewMessage = _T("Source file does not exist.");
                continue;
            }

            const std::string stem = PathStem(item.inFile);
            const std::string expanded = ExpandRenameTemplate(
                settings.nameTemplate, stem, settings.startIndex + i,
                settings.numberWidth);
            if (expanded.empty())
            {
                item.previewStatus = RENAME_PREVIEW_INVALID;
                item.previewMessage =
                    _T("Name template produced an empty name.");
                continue;
            }

            const std::string name =
                expanded + SourceExtensionWithDot(item.inFile);
            const RenameNameError nameError = ValidateRenameFileName(name);
            if (nameError != RENAME_NAME_OK)
            {
                item.previewStatus = RENAME_PREVIEW_INVALID;
                item.previewMessage = RenameNameErrorMessage(nameError);
                continue;
            }

            targetName[i] = name;
            item.outFile = JoinDir(settings.inputDir, name);

            if (name == fileName[i])
            {
                item.previewStatus = RENAME_PREVIEW_UNCHANGED;
                continue;
            }

            if (RenamePathTooLong(item.outFile))
            {
                item.previewStatus = RENAME_PREVIEW_INVALID;
                item.previewMessage = _T("Invalid file name: too long.");
                continue;
            }

            if (NormalizePathForCompare(name)
                == NormalizePathForCompare(fileName[i]))
            {
                // Case-only rename. It is actionable, but the target path
                // normalizes to the source path.
                targetNorm[i] = sourceNorm[i];
                moving[i] = true;
                continue;
            }

            targetNorm[i] = NormalizePathForCompare(item.outFile);
            moving[i] = true;
        }

        if (settings.conflictPolicy == RENAME_CONFLICT_AUTO_NUMBER)
        {
            std::unordered_set<std::string> usedTargets;
            for (int i = 0; i < count; ++i)
            {
                RenameFileItem& item = items[i];
                if (item.previewStatus == RENAME_PREVIEW_INVALID)
                    continue;
                if (item.previewStatus == RENAME_PREVIEW_UNCHANGED)
                {
                    usedTargets.insert(
                        NormalizePathForCompare(item.outFile));
                    continue;
                }
                if (targetNorm[i] == sourceNorm[i])
                {
                    // Case-only rename.
                    item.outFile = JoinDir(settings.inputDir, targetName[i]);
                    usedTargets.insert(targetNorm[i]);
                    continue;
                }

                std::string candidateName = targetName[i];
                std::string candidatePath =
                    JoinDir(settings.inputDir, candidateName);
                std::string candidateNorm =
                    NormalizePathForCompare(candidatePath);
                int suffix = 1;
                while (RenamePathExists(candidatePath)
                    || sourceSet.count(candidateNorm) > 0
                    || usedTargets.count(candidateNorm) > 0)
                {
                    candidateName = AppendRenameNumber(targetName[i], suffix);
                    const RenameNameError nameError =
                        ValidateRenameFileName(candidateName);
                    if (nameError != RENAME_NAME_OK)
                    {
                        item.previewStatus = RENAME_PREVIEW_INVALID;
                        item.previewMessage =
                            RenameNameErrorMessage(nameError);
                        candidateName.clear();
                        break;
                    }
                    candidatePath = JoinDir(settings.inputDir, candidateName);
                    candidateNorm = NormalizePathForCompare(candidatePath);
                    ++suffix;
                }
                if (item.previewStatus == RENAME_PREVIEW_INVALID)
                    continue;
                if (RenamePathTooLong(candidatePath))
                {
                    item.previewStatus = RENAME_PREVIEW_INVALID;
                    item.previewMessage = _T("Invalid file name: too long.");
                    continue;
                }

                item.outFile = candidatePath;
                targetNorm[i] = candidateNorm;
                usedTargets.insert(candidateNorm);
            }
        }
        else
        {
            std::unordered_map<std::string, std::vector<int>> targetGroups;
            for (int i = 0; i < count; ++i)
            {
                if (items[i].previewStatus == RENAME_PREVIEW_READY
                    && moving[i])
                    targetGroups[targetNorm[i]].push_back(i);
            }
            for (const auto& group : targetGroups)
            {
                if (group.second.size() < 2)
                    continue;
                for (int index : group.second)
                {
                    items[index].previewStatus = RENAME_PREVIEW_CONFLICT;
                    items[index].previewMessage =
                        _T("Duplicate target name.");
                    moving[index] = false;
                }
            }

            bool changed = true;
            while (changed)
            {
                changed = false;
                for (int i = 0; i < count; ++i)
                {
                    RenameFileItem& item = items[i];
                    if (item.previewStatus != RENAME_PREVIEW_READY
                        || !moving[i])
                        continue;
                    if (targetNorm[i] == sourceNorm[i])
                        continue;
                    if (!RenamePathExists(item.outFile))
                        continue;

                    const auto ownerIt = sourceOwner.find(targetNorm[i]);
                    if (ownerIt == sourceOwner.end())
                    {
                        item.previewStatus = RENAME_PREVIEW_CONFLICT;
                        item.previewMessage = _T("Target already exists.");
                        moving[i] = false;
                        changed = true;
                        continue;
                    }

                    const int owner = ownerIt->second;
                    if (owner == i)
                        continue;
                    if (!moving[owner])
                    {
                        item.previewStatus = RENAME_PREVIEW_CONFLICT;
                        item.previewMessage = _T("Target already exists.");
                        moving[i] = false;
                        changed = true;
                    }
                }
            }
        }

        skippedCount = CountPreviewStatus(RENAME_PREVIEW_UNCHANGED)
            + CountPreviewStatus(RENAME_PREVIEW_CONFLICT);
        previewSignature = BuildPreviewSignature();
    }

    void BatchRenameJob::Start()
    {
        if (!CanStart())
            return;

        RebuildPreview();
        if (!CanStart())
            return;

        Join();

        std::vector<int> actionable;
        {
            std::lock_guard<std::mutex> lock(progress.resultMutex);
            for (size_t i = 0; i < items.size(); ++i)
            {
                RenameFileItem& item = items[i];
                item.tempFile.clear();
                item.errorMessage.clear();
                if (item.previewStatus == RENAME_PREVIEW_READY)
                {
                    item.runStatus = RENAME_RUN_PENDING;
                    actionable.push_back(static_cast<int>(i));
                }
                else
                {
                    item.runStatus = RENAME_RUN_SKIPPED;
                }
            }
        }

        renamedPairs.clear();
        pathsSynced = false;
        finalizing = false;
        skippedCount = CountPreviewStatus(RENAME_PREVIEW_UNCHANGED)
            + CountPreviewStatus(RENAME_PREVIEW_CONFLICT);
        progress.Reset(static_cast<int>(actionable.size()));
        progress.running = true;
        progress.thread = std::thread(&BatchRenameJob::Run, this, settings);
    }

    void BatchRenameJob::Cancel()
    {
        progress.Cancel();
    }

    void BatchRenameJob::Join()
    {
        progress.Join();
    }

    bool BatchRenameJob::IsRunning() const
    {
        return progress.running.load();
    }

    void BatchRenameJob::Run(BatchRenameJob* job,
        BatchRenameSettings settings)
    {
        (void)settings;

        std::vector<int> actionable;
        {
            std::lock_guard<std::mutex> lock(job->progress.resultMutex);
            for (size_t i = 0; i < job->items.size(); ++i)
            {
                if (job->items[i].previewStatus == RENAME_PREVIEW_READY)
                    actionable.push_back(static_cast<int>(i));
            }
        }

        const int total = static_cast<int>(actionable.size());
        job->progress.total = total;
        job->progress.current = 0;
        job->progress.progress = 0;
        job->progress.successCount = 0;
        job->progress.failCount = 0;

        int completed = 0;
        std::vector<int> staged;
        staged.reserve(actionable.size());

        for (int index = 0; index < total; ++index)
        {
            if (!job->progress.running.load())
                break;

            const int itemIndex = actionable[index];
            std::string inFile;
            {
                std::lock_guard<std::mutex> lock(job->progress.resultMutex);
                inFile = job->items[itemIndex].inFile;
            }

            std::string errorMessage;
            bool success = RenamePathExists(inFile)
                && !IsDirectoryPath(inFile);
            std::string tempPath;
            if (!success)
            {
                errorMessage = _T("Source file no longer exists.");
            }
            else
            {
                tempPath = RenameMakeTempPath(inFile);
                success = RenameNoReplace(inFile, tempPath, errorMessage);
            }

            {
                std::lock_guard<std::mutex> lock(job->progress.resultMutex);
                RenameFileItem& item = job->items[itemIndex];
                if (success)
                {
                    item.tempFile = tempPath;
                    staged.push_back(itemIndex);
                }
                else
                {
                    item.runStatus = RENAME_RUN_FAILED;
                    item.errorMessage = errorMessage;
                    job->progress.failCount++;
                    ++completed;
                }
                job->progress.current = completed;
            }

            job->progress.progress = total > 0
                ? ((index + 1) * 50) / total : 50;
        }

        if (!job->progress.running.load())
        {
            for (auto it = staged.rbegin(); it != staged.rend(); ++it)
            {
                const int itemIndex = *it;
                std::string tempPath;
                std::string inFile;
                {
                    std::lock_guard<std::mutex> lock(
                        job->progress.resultMutex);
                    tempPath = job->items[itemIndex].tempFile;
                    inFile = job->items[itemIndex].inFile;
                }

                std::string errorMessage;
                const bool restored = RenameNoReplace(tempPath, inFile,
                    errorMessage);
                {
                    std::lock_guard<std::mutex> lock(
                        job->progress.resultMutex);
                    RenameFileItem& item = job->items[itemIndex];
                    item.runStatus = restored
                        ? RENAME_RUN_CANCELLED : RENAME_RUN_FAILED;
                    item.errorMessage = restored
                        ? std::string(_T("Cancelled")) : errorMessage;
                    if (restored)
                        item.tempFile.clear();
                    if (!restored)
                        job->progress.failCount++;
                }
            }

            {
                std::lock_guard<std::mutex> lock(job->progress.resultMutex);
                for (int itemIndex : actionable)
                {
                    RenameFileItem& item = job->items[itemIndex];
                    if (item.runStatus == RENAME_RUN_PENDING)
                    {
                        item.runStatus = RENAME_RUN_CANCELLED;
                        item.errorMessage = _T("Cancelled");
                    }
                }
            }

            job->finalizing = false;
            job->progress.running = false;
            return;
        }

        job->finalizing = true;
        for (size_t index = 0; index < staged.size(); ++index)
        {
            const int itemIndex = staged[index];
            std::string tempPath;
            std::string outFile;
            std::string inFile;
            {
                std::lock_guard<std::mutex> lock(job->progress.resultMutex);
                tempPath = job->items[itemIndex].tempFile;
                outFile = job->items[itemIndex].outFile;
                inFile = job->items[itemIndex].inFile;
            }

            std::string errorMessage;
            const bool success = RenameNoReplace(tempPath, outFile,
                errorMessage);

            if (success)
            {
                std::lock_guard<std::mutex> lock(job->progress.resultMutex);
                RenameFileItem& item = job->items[itemIndex];
                item.runStatus = RENAME_RUN_SUCCESS;
                item.errorMessage.clear();
                item.tempFile.clear();
                job->renamedPairs.emplace_back(inFile, outFile);
                job->progress.successCount++;
                ++completed;
                job->progress.current = completed;
            }
            else
            {
                std::string restoreError;
                const bool restored = RenameNoReplace(tempPath, inFile,
                    restoreError);
                std::lock_guard<std::mutex> lock(job->progress.resultMutex);
                RenameFileItem& item = job->items[itemIndex];
                item.runStatus = RENAME_RUN_FAILED;
                item.errorMessage = errorMessage;
                if (restored)
                    item.tempFile.clear();
                else if (!restoreError.empty())
                    item.errorMessage += " " + restoreError;
                job->progress.failCount++;
                ++completed;
                job->progress.current = completed;
            }

            job->progress.progress = total > 0
                ? 50 + static_cast<int>(
                    ((index + 1) * 50) / staged.size())
                : 100;
        }

        job->progress.progress = 100;
        job->progress.current = completed;
        job->finalizing = false;
        job->progress.running = false;
    }

} // namespace Application
