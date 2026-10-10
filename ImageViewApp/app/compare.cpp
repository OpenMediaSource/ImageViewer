// Image Compare window — Verify mode.
//
// Compares two open images on three levels:
//   1. File bytes    — streaming diff scan (first difference, count, samples)
//   2. File MD5      — streamed digest of each file
//   3. Decoded pixels — MD5 of the normalized RGBA pixel data + diff stats
//
// All heavy work runs on a single worker thread (LoadThreadProc pattern);
// the UI thread only spawns/polls/reaps it. Pixel data is kept alive across
// ImageContext deletion through Mat's shared_ptr shallow copies.

#include "compare.h"

#include "imgui.h"
#include "i18n.h"

#include "image.h"
#include "imageformat.h"
#include "imageutils.h"
#include "md5.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <atomic>
#include <thread>
#if 0
namespace Application
{
    // ========================================================================
    // Worker parameter block (owned by CompareContext; the thread never
    // deletes it — the UI thread reaps it after `done` is observed).
    // ========================================================================
    struct VerifyWorkerParams
    {
        std::string pathA;                  // value copies
        std::string pathB;
        Image::Mat imgA;                  // shallow copies: shared_ptr keeps
        Image::Mat imgB;                  //   the pixel data alive
        bool hasA = false;                  // image loaded at spawn time
        bool hasB = false;
        std::atomic<float> progress{ 0.0f };
        std::atomic<bool> done{ false };
        std::atomic<bool> cancel{ false };
    };

    // ========================================================================
    // Compare window state (private; AppContext only holds an opaque pointer)
    // ========================================================================
    struct CompareContext
    {
        int slotA = -1;                     // imageContext slot, -1 = none
        int slotB = -1;
        int viewMode = 0;                   // 0 = Verify (more modes later)
        bool resultValid = false;
        bool verifyDirty = true;            // sources/options changed → re-run

        VerifyWorkerParams* wp = nullptr;   // non-null while worker runs
        std::thread worker;
    };

    // ========================================================================
    // Helpers
    // ========================================================================

    // Normalize a display Mat to 8-bit RGBA (gray/RGB are expanded, alpha
    // forced to 0xFF). 4-channel input is returned as-is (shared data).
    // Returns an empty Mat for unsupported inputs.
    static Image::Mat ToRgbaMat(const Image::Mat& src)
    {
        if (src.Empty() || src.Depth() != Image::CV_8U)
            return Image::Mat();
        const int ch = src.Channels();
        if (ch == 4)
            return src;
        if (ch != 1 && ch != 3)
            return Image::Mat();

        const int cols = src.Cols();
        const int rows = src.Rows();
        Image::Mat dst(cols, rows, 4, Image::CV_8U);

        const int srcStep = src.Step();
        const unsigned char* sp = src.Ptr<unsigned char>(0);
        unsigned char* dp = dst.Data();
        for (int r = 0; r < rows; ++r)
        {
            const unsigned char* srow = sp + (size_t)r * (size_t)srcStep;
            unsigned char* drow = dp + (size_t)r * (size_t)cols * 4;
            for (int c = 0; c < cols; ++c)
            {
                const unsigned char* s = srow + (size_t)c * ch;
                unsigned char* d = drow + (size_t)c * 4;
                if (ch == 1)
                {
                    d[0] = d[1] = d[2] = s[0];
                }
                else
                {
                    d[0] = s[0];
                    d[1] = s[1];
                    d[2] = s[2];
                }
                d[3] = 0xFF;
            }
        }
        return dst;
    }

    static bool SlotIsValid(AppContext* appCtx, int slot)
    {
        return slot >= 0 && slot < MAX_IMAGE_WINDOW_COUNT &&
            appCtx->imageBits.test((size_t)slot) &&
            appCtx->imageContext[slot] != nullptr;
    }

    // Stop the running worker (blocks until it exits — chunk-granular, fast)
    // and free its parameter block. Discards any in-flight result.
    static void CancelVerifyWorker(CompareContext* cmp)
    {
        if (cmp->wp != nullptr)
            cmp->wp->cancel.store(true);
        if (cmp->worker.joinable())
            cmp->worker.join();
        if (cmp->wp != nullptr)
        {
            delete cmp->wp;
            cmp->wp = nullptr;
        }
    }

    static void SpawnVerifyWorker(AppContext* appCtx, CompareContext* cmp)
    {
        CancelVerifyWorker(cmp);    // defensive; caller already ensures idle

        auto* wp = new VerifyWorkerParams();
        wp->opts = cmp->opts;
        QueryImageForCompare(appCtx, cmp->slotA, &wp->pathA, &wp->imgA, &wp->hasA);
        QueryImageForCompare(appCtx, cmp->slotB, &wp->pathB, &wp->imgB, &wp->hasB);

        cmp->wp = wp;
        cmp->worker = std::thread([](VerifyWorkerParams* p) {
            ImageProcess::VerifyResult& r = p->result;

            // ---- file level: streaming MD5 + byte diff scan ----
            ImageProcess::CompareFiles(p->pathA, p->pathB, p->opts, &r,
                &p->progress, &p->cancel);

            // ---- pixel level: only when both images were loaded at spawn ----
            if (!p->cancel.load() && p->hasA && p->hasB &&
                !p->imgA.Empty() && !p->imgB.Empty())
            {
                Image::Mat ra = ToRgbaMat(p->imgA);
                Image::Mat rb = ToRgbaMat(p->imgB);
                if (!ra.Empty() && !rb.Empty())
                {
                    const size_t bytesA = (size_t)ra.Step() * (size_t)ra.Rows();
                    const size_t bytesB = (size_t)rb.Step() * (size_t)rb.Rows();
                    ImageUtils::MD5::Digest(ra.Data(), bytesA, r.pixelMd5A);
                    ImageUtils::MD5::Digest(rb.Data(), bytesB, r.pixelMd5B);

                    ImageProcess::ImageBufferView va;
                    va.data = ra.Data();
                    va.width = ra.Cols();
                    va.height = ra.Rows();
                    va.format = Format::IMAGE_FORMAT_RGBA;
                    ImageProcess::ImageBufferView vb;
                    vb.data = rb.Data();
                    vb.width = rb.Cols();
                    vb.height = rb.Rows();
                    vb.format = Format::IMAGE_FORMAT_RGBA;

                    ImageProcess::ComparePixels(va, vb, 0, &r.pixelStats);
                    r.pixelValid = true;
                }
            }

            p->progress.store(1.0f);
            p->done.store(true);
            // NOTE: p is NOT deleted here — the UI thread reaps it.
        }, wp);

        cmp->verifyDirty = false;
    }

    static void FormatBytes(char* buf, size_t bufSize, long long bytes)
    {
        if (bytes < 0)
            snprintf(buf, bufSize, "?");
        else if (bytes < 1024)
            snprintf(buf, bufSize, "%lld B", bytes);
        else if (bytes < 1024LL * 1024)
            snprintf(buf, bufSize, "%.2f KiB", bytes / 1024.0);
        else if (bytes < 1024LL * 1024 * 1024)
            snprintf(buf, bufSize, "%.2f MiB", bytes / (1024.0 * 1024.0));
        else
            snprintf(buf, bufSize, "%.2f GiB", bytes / (1024.0 * 1024.0 * 1024.0));
    }

    // ========================================================================
    // Lifecycle
    // ========================================================================

    void OpenCompareWindow(AppContext* appCtx)
    {
        if (appCtx == nullptr || appCtx->compareCtx != nullptr)
            return;
        appCtx->compareCtx = new CompareContext();
    }

    void CloseCompareWindow(AppContext* appCtx)
    {
        if (appCtx == nullptr || appCtx->compareCtx == nullptr)
            return;
        CompareContext* cmp = (CompareContext*)appCtx->compareCtx;
        CancelVerifyWorker(cmp);
        delete cmp;
        appCtx->compareCtx = nullptr;
    }

    // ========================================================================
    // Rendering
    // ========================================================================

    static void RenderVerifyReport(CompareContext* cmp)
    {
        const ImageProcess::VerifyResult& r = cmp->result;

        const ImVec4 colOk(0.30f, 0.85f, 0.35f, 1.0f);
        const ImVec4 colWarn(0.90f, 0.75f, 0.20f, 1.0f);
        const ImVec4 colBad(0.90f, 0.35f, 0.30f, 1.0f);
        const ImVec4 colGray(0.60f, 0.60f, 0.60f, 1.0f);

        ImGui::Separator();
        if (!r.fileReadOk)
        {
            ImGui::TextColored(colBad, "%s", _T("Failed to open one or both files"));
            return;
        }

        char bufA[64], bufB[64];
        FormatBytes(bufA, sizeof(bufA), r.fileSizeA);
        FormatBytes(bufB, sizeof(bufB), r.fileSizeB);

        const bool md5FileEqual = (std::memcmp(r.fileMd5A, r.fileMd5B, 16) == 0);
        const bool pixelMd5Equal = (std::memcmp(r.pixelMd5A, r.pixelMd5B, 16) == 0);

        ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg;
        if (ImGui::BeginTable("##cmpVerify", 4, tableFlags))
        {
            ImGui::TableSetupColumn(_T("Item"));
            ImGui::TableSetupColumn("A");
            ImGui::TableSetupColumn("B");
            ImGui::TableSetupColumn(_T("Result"));
            ImGui::TableHeadersRow();

            // ---- file size ----
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::TextUnformatted(_T("File size"));
            ImGui::TableNextColumn(); ImGui::TextUnformatted(bufA);
            ImGui::TableNextColumn(); ImGui::TextUnformatted(bufB);
            ImGui::TableNextColumn();
            ImGui::TextColored(r.fileSizeA == r.fileSizeB ? colOk : colBad,
                "%s", r.fileSizeA == r.fileSizeB ? _T("SAME") : _T("DIFF"));

            // ---- file MD5 ----
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::TextUnformatted(_T("File MD5"));
            ImGui::TableNextColumn();
            {
                ImGui::PushID("md5A");
                ImGui::TextUnformatted(ImageUtils::MD5::ToHex(r.fileMd5A).c_str());
                if (ImGui::SmallButton(_T("Copy")))
                    ImGui::SetClipboardText(ImageUtils::MD5::ToHex(r.fileMd5A).c_str());
                ImGui::PopID();
            }
            ImGui::TableNextColumn();
            {
                ImGui::PushID("md5B");
                ImGui::TextUnformatted(ImageUtils::MD5::ToHex(r.fileMd5B).c_str());
                if (ImGui::SmallButton(_T("Copy")))
                    ImGui::SetClipboardText(ImageUtils::MD5::ToHex(r.fileMd5B).c_str());
                ImGui::PopID();
            }
            ImGui::TableNextColumn();
            ImGui::TextColored(md5FileEqual ? colOk : colBad, "%s",
                md5FileEqual ? _T("SAME") : _T("DIFF"));

            // ---- pixel MD5 ----
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::TextUnformatted(_T("Pixel MD5 (RGBA)"));
            if (r.pixelValid)
            {
                ImGui::TableNextColumn();
                ImGui::PushID("pmd5A");
                ImGui::TextUnformatted(ImageUtils::MD5::ToHex(r.pixelMd5A).c_str());
                if (ImGui::SmallButton(_T("Copy")))
                    ImGui::SetClipboardText(ImageUtils::MD5::ToHex(r.pixelMd5A).c_str());
                ImGui::PopID();
                ImGui::TableNextColumn();
                ImGui::PushID("pmd5B");
                ImGui::TextUnformatted(ImageUtils::MD5::ToHex(r.pixelMd5B).c_str());
                if (ImGui::SmallButton(_T("Copy")))
                    ImGui::SetClipboardText(ImageUtils::MD5::ToHex(r.pixelMd5B).c_str());
                ImGui::PopID();
                ImGui::TableNextColumn();
                ImGui::TextColored(pixelMd5Equal ? colOk : colBad, "%s",
                    pixelMd5Equal ? _T("SAME") : _T("DIFF"));
            }
            else
            {
                ImGui::TableNextColumn(); ImGui::TextColored(colGray, "%s",
                    _T("not loaded"));
                ImGui::TableNextColumn(); ImGui::TextColored(colGray, "%s",
                    _T("not loaded"));
                ImGui::TableNextColumn(); ImGui::TextUnformatted("-");
            }
            ImGui::EndTable();
        }

        // ---- byte comparison details ----
        ImGui::Separator();
        if (r.fileIdentical)
        {
            ImGui::TextColored(colOk, "%s", _T("Files are identical (byte-for-byte)"));
        }
        else
        {
            if (r.firstDiffOffset >= 0)
            {
                ImGui::TextColored(colBad, "%s 0x%llX (%lld)",
                    _T("First difference at offset:"), r.firstDiffOffset,
                    r.firstDiffOffset);
                if (r.byteScanComplete)
                {
                    ImGui::Text("%s: %lld", _T("Different bytes"), r.diffByteCount);
                }
                else
                {
                    ImGui::TextColored(colGray, "%s",
                        _T("Scan stopped at first difference (fast mode)"));
                }
            }
            else if (r.fileSizeA != r.fileSizeB)
            {
                ImGui::TextColored(colWarn, "%s",
                    _T("Common part identical, file sizes differ"));
            }

            if (!r.diffSamples.Empty())
            {
                if (ImGui::BeginTable("##cmpSamples", 3, tableFlags))
                {
                    ImGui::TableSetupColumn(_T("Offset"));
                    ImGui::TableSetupColumn("A");
                    ImGui::TableSetupColumn("B");
                    ImGui::TableHeadersRow();
                    const size_t count = r.diffSamples.size();
                    const size_t show = count > 16 ? 16 : count;
                    for (size_t i = 0; i < show; ++i)
                    {
                        const ImageProcess::ByteDiffSample& s = r.diffSamples[i];
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::Text("0x%llX", s.offset);
                        ImGui::TableNextColumn();
                        ImGui::Text("0x%02X", s.a);
                        ImGui::TableNextColumn();
                        ImGui::Text("0x%02X", s.b);
                    }
                    ImGui::EndTable();
                    if (count > show)
                        ImGui::TextColored(colGray, "... %s %zu",
                            _T("more samples not shown"), count - show);
                }
            }
        }

        // ---- pixel statistics ----
        ImGui::Separator();
        if (r.pixelValid)
        {
            const ImageProcess::CompareStats& ps = r.pixelStats;
            ImGui::Text("%s: %d x %d %s", _T("Pixels compared"),
                ps.intersectW, ps.intersectH, _T("(intersection)"));
            ImGui::Text("%s: %d   %s: %.3f   RMS: %.3f",
                _T("Max delta"), ps.maxDelta, _T("Mean"), ps.meanDelta);
            ImGui::Text("%s: %lld (%.4f%%)", _T("Different pixels"),
                ps.diffPixels, ps.diffRatio * 100.0);
            if (ps.diffPixels > 0)
            {
                ImGui::Text("%s: (%d, %d) %d x %d", _T("Region"),
                    ps.bboxX, ps.bboxY, ps.bboxW, ps.bboxH);
            }
            else
            {
                ImGui::TextColored(colOk, "%s", _T("Pixels are identical"));
            }
        }
        else
        {
            ImGui::TextColored(colGray, "%s",
                _T("Pixel comparison pending (image still loading)"));
        }

        // ---- verdict banner ----
        ImGui::Separator();
        if (r.fileIdentical)
        {
            ImGui::TextColored(colOk, "%s", _T("VERDICT: Files are identical"));
        }
        else if (r.pixelValid && r.pixelStats.identical)
        {
            ImGui::TextColored(colWarn, "%s",
                _T("VERDICT: Pixels identical, files differ (container/compression)"));
        }
        else if (r.pixelValid)
        {
            ImGui::TextColored(colBad, "%s", _T("VERDICT: Images differ"));
        }
        else
        {
            ImGui::TextColored(colWarn, "%s",
                _T("VERDICT: Files differ (pixel check pending)"));
        }
    }

    void RenderCompareWindow(AppContext* appCtx)
    {
        if (appCtx == nullptr || appCtx->compareCtx == nullptr)
            return;
        CompareContext* cmp = (CompareContext*)appCtx->compareCtx;

        // ------------------------------------------------------------------
        // Poll a finished worker (also runs while the window is collapsed).
        // ------------------------------------------------------------------
        if (cmp->wp != nullptr && cmp->wp->done.load())
        {
            if (cmp->worker.joinable())
                cmp->worker.join();
            if (!cmp->wp->cancel.load())
            {
                cmp->result = std::move(cmp->wp->result);
                cmp->resultValid = true;

                // The pixel part was skipped because an image was still
                // loading — auto re-run once both are loaded. Bounded: empty
                // Mats (failed loads) never trigger the retry.
                if (!cmp->result.pixelValid &&
                    SlotIsValid(appCtx, cmp->slotA) && SlotIsValid(appCtx, cmp->slotB))
                {
                    Image::Mat ia, ib;
                    std::string pa, pb;
                    bool la = false, lb = false;
                    if (QueryImageForCompare(appCtx, cmp->slotA, &pa, &ia, &la) &&
                        QueryImageForCompare(appCtx, cmp->slotB, &pb, &ib, &lb) &&
                        la && lb && !ia.Empty() && !ib.Empty())
                    {
                        cmp->verifyDirty = true;
                    }
                }
            }
            delete cmp->wp;
            cmp->wp = nullptr;
        }

        // ------------------------------------------------------------------
        // Auto-run when sources/options changed and both slots are valid.
        // ------------------------------------------------------------------
        if (cmp->wp == nullptr && cmp->verifyDirty &&
            SlotIsValid(appCtx, cmp->slotA) && SlotIsValid(appCtx, cmp->slotB))
        {
            SpawnVerifyWorker(appCtx, cmp);
        }

        // ------------------------------------------------------------------
        // Window
        // ------------------------------------------------------------------
        ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(0, 0),ImGuiCond_Appearing);
        ImGui::SetNextWindowSize(ImVec2(vp->Size.x, vp->Size.y),ImGuiCond_Appearing);

        bool windowOpen = true;
        if (!ImGui::Begin(_T("Image Compare"), &windowOpen))
        {
            ImGui::End();
        }
        else
        {
            std::vector<CompareImageEntry> entries = QueryOpenImages(appCtx);

            auto currentLabel = [&](int slot) -> std::string {
                if (slot < 0)
                    return std::string("(") + _T("none") + ")";
                for (const CompareImageEntry& e : entries)
                {
                    if (e.slot == slot)
                    {
                        char b[512];
                        snprintf(b, sizeof(b), "ID %d: %s", e.imageID,
                            e.fileName.c_str());
                        return std::string(b);
                    }
                }
                return std::string("(") + _T("closed") + ")";
            };

            // ---- A / B selection ----
            const float halfW =
                (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;

            ImGui::SetNextItemWidth(halfW);
            if (ImGui::BeginCombo(_T("Image A##cmpA"),
                currentLabel(cmp->slotA).c_str()))
            {
                for (const CompareImageEntry& e : entries)
                {
                    char label[512];
                    snprintf(label, sizeof(label), "ID %d: %s%s", e.imageID,
                        e.fileName.c_str(), e.loaded ? "" : " [loading]");
                    if (ImGui::Selectable(label, cmp->slotA == e.slot) &&
                        cmp->slotA != e.slot)
                    {
                        CancelVerifyWorker(cmp);
                        cmp->slotA = e.slot;
                        cmp->verifyDirty = true;
                    }
                }
                ImGui::EndCombo();
            }

            ImGui::SetNextItemWidth(halfW);
            ImGui::SameLine();
            if (ImGui::BeginCombo(_T("Image B##cmpB"),
                currentLabel(cmp->slotB).c_str()))
            {
                for (const CompareImageEntry& e : entries)
                {
                    char label[512];
                    snprintf(label, sizeof(label), "ID %d: %s%s", e.imageID,
                        e.fileName.c_str(), e.loaded ? "" : " [loading]");
                    if (ImGui::Selectable(label, cmp->slotB == e.slot) &&
                        cmp->slotB != e.slot)
                    {
                        CancelVerifyWorker(cmp);
                        cmp->slotB = e.slot;
                        cmp->verifyDirty = true;
                    }
                }
                ImGui::EndCombo();
            }

            // ---- options ----
            bool fastMode = !cmp->opts.fullByteScan;
            if (ImGui::Checkbox(_T("Stop at first difference"), &fastMode))
            {
                cmp->opts.stopAtFirstDiff = fastMode;
                cmp->opts.fullByteScan = !fastMode;
                CancelVerifyWorker(cmp);
                cmp->verifyDirty = true;
            }

            // ---- run / progress ----
            if (cmp->wp != nullptr)
            {
                if (ImGui::Button(_T("Cancel")))
                    cmp->wp->cancel.store(true);    // result discarded on reap
                ImGui::SameLine();
                char overlay[64];
                snprintf(overlay, sizeof(overlay), "%s", _T("Scanning..."));
                ImGui::ProgressBar(cmp->wp->progress.load(), ImVec2(-1.0f, 0.0f),
                    overlay);
            }
            else
            {
                const bool canRun = SlotIsValid(appCtx, cmp->slotA) &&
                    SlotIsValid(appCtx, cmp->slotB);
                if (!canRun)
                    ImGui::BeginDisabled();
                if (ImGui::Button(_T("Run")))
                    cmp->verifyDirty = true;        // spawn happens next frame
                if (!canRun)
                    ImGui::EndDisabled();
                ImGui::SameLine();
                ImGui::TextUnformatted(cmp->resultValid
                    ? _T("Results below")
                    : _T("Select two images to compare"));
            }

            // ---- report ----
            if (cmp->resultValid)
                RenderVerifyReport(cmp);

            ImGui::End();
        }

        if (!windowOpen)
            CloseCompareWindow(appCtx);
    }

    // ========================================================================
    // Compare window data bridge — narrow access to ImageContext internals
    // (the full definition is private to app.cpp; compare.cpp only sees the
    // entries/snapshots declared in compare.h).
    // ========================================================================
    std::vector<CompareImageEntry> QueryOpenImages(AppContext* appCtx)
    {
        std::vector<CompareImageEntry> list;
        for (std::size_t i = 0; i < appCtx->imageBits.size(); ++i)
        {
            if (!appCtx->imageBits.test(i))
                continue;
            ImageContext* imgCtx = appCtx->imageContext[i];
            if (imgCtx == nullptr)
                continue;
            CompareImageEntry entry;
            entry.slot = (int)i;
            entry.imageID = imgCtx->imageID;
            entry.fileName = ImageUtils::GetFileName(imgCtx->path);
            entry.loaded = imgCtx->hasImageLoaded;
            list.push_back(entry);
        }
        return list;
    }

    bool QueryImageForCompare(AppContext* appCtx, int slot,
        std::string* outPath, Image::Mat* outImage, bool* outLoaded)
    {
        if (slot < 0 || slot >= MAX_IMAGE_WINDOW_COUNT)
            return false;
        if (!appCtx->imageBits.test((std::size_t)slot))
            return false;
        ImageContext* imgCtx = appCtx->imageContext[slot];
        if (imgCtx == nullptr)
            return false;
        if (outPath)
            *outPath = imgCtx->path;
        if (outImage)
            *outImage = imgCtx->image;      // shallow copy (shared data)
        if (outLoaded)
            *outLoaded = imgCtx->hasImageLoaded;
        return true;
    }
} // namespace Application
#endif