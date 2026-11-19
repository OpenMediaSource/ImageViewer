#ifndef IMAGEVIEW_APP_RENAME_JOB_H
#define IMAGEVIEW_APP_RENAME_JOB_H

// Batch rename planning and worker state.
//
// This header stays free of ImGui / OpenGL dependencies. The panel in
// batch_rename.* only reads job state and calls ScanFiles() / Start() /
// Cancel() / Join(). All file mutations happen on the worker thread.

#include <atomic>
#include <string>
#include <utility>
#include <vector>

#include "image_job.h"

namespace Application
{
    enum RenameFilterMode
    {
        RENAME_FILTER_IMAGES = 0,
        RENAME_FILTER_ALL_FILES = 1
    };

    enum RenameConflictPolicy
    {
        RENAME_CONFLICT_SKIP = 0,
        RENAME_CONFLICT_AUTO_NUMBER = 1
    };

    enum RenamePreviewStatus
    {
        RENAME_PREVIEW_READY = 0,
        RENAME_PREVIEW_UNCHANGED,
        RENAME_PREVIEW_CONFLICT,
        RENAME_PREVIEW_INVALID
    };

    enum RenameRunStatus
    {
        RENAME_RUN_PENDING = 0,
        RENAME_RUN_SUCCESS,
        RENAME_RUN_FAILED,
        RENAME_RUN_SKIPPED,
        RENAME_RUN_CANCELLED
    };

    struct RenameFileItem
    {
        std::string inFile;
        std::string outFile;
        std::string tempFile;
        int previewStatus = RENAME_PREVIEW_READY;
        int runStatus = RENAME_RUN_PENDING;
        std::string previewMessage;
        std::string errorMessage;
    };

    struct BatchRenameSettings
    {
        std::string inputDir = ".";
        int filterMode = RENAME_FILTER_IMAGES;
        std::string nameTemplate = "{name}_{index}";
        int startIndex = 1;
        int numberWidth = 4;
        int conflictPolicy = RENAME_CONFLICT_SKIP;
    };

    struct BatchRenameJob
    {
        BatchRenameSettings settings;
        // Input formats used to derive the extension list for the Images
        // filter. Empty means "no image formats available".
        std::vector<int> imageFormats;
        std::vector<RenameFileItem> items;
        BatchProgress progress;
        std::atomic<int> skippedCount{ 0 };
        std::atomic<bool> finalizing{ false };

        // Snapshot of the scan settings. Start is only allowed while this
        // still matches the live settings.
        std::string scanSignature;
        std::string previewSignature;
        std::string scanMessage;

        // Successful old/new pairs, consumed by the UI after the worker
        // finishes to keep open images and the recent-files list in sync.
        std::vector<std::pair<std::string, std::string>> renamedPairs;
        bool pathsSynced = false;

        std::string BuildScanSignature() const;
        std::string BuildPreviewSignature() const;
        bool CanStart() const;
        int CountActionable() const;
        int CountPreviewStatus(int status) const;
        void EnsurePreview();
        void ScanFiles();
        void RebuildPreview();
        void Start();
        void Cancel();
        void Join();
        bool IsRunning() const;

    private:
        std::vector<std::string> BuildImageExtensions() const;
        static void Run(BatchRenameJob* job, BatchRenameSettings settings);
    };

} // namespace Application

#endif // IMAGEVIEW_APP_RENAME_JOB_H
