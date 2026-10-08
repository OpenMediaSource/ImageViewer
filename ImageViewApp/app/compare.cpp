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
#include "md5.h"
#include "imagecompare.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <atomic>
#include <thread>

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
        NsImage::Mat imgA;                  // shallow copies: shared_ptr keeps
        NsImage::Mat imgB;                  //   the pixel data alive
        bool hasA = false;                  // image loaded at spawn time
        bool hasB = false;
        NsProcess::VerifyOptions opts;
        std::atomic<float> progress{ 0.0f };
        std::atomic<bool> done{ false };
        std::atomic<bool> cancel{ false };
        NsProcess::VerifyResult result;
    };

    // ========================================================================
    // Compare window state (private; AppContext only holds an opaque pointer)
    // ========================================================================
    struct CompareContext
    {
        int slotA = -1;                     // imageContext slot, -1 = none
        int slotB = -1;
        int viewMode = 0;                   // 0 = Verify (more modes later)

        NsProcess::VerifyOptions opts;      // driven by the UI below
        NsProcess::VerifyResult result;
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
    static NsImage::Mat ToRgbaMat(const NsImage::Mat& src)
    {
        if (src.empty() || src.depth() != NsImage::CV_8U)
            return NsImage::Mat();
        const int ch = src.channels();
        if (ch == 4)
            return src;
        if (ch != 1 && ch != 3)
            return NsImage::Mat();

        const int cols = src.cols();
        const int rows = src.rows();
        NsImage::Mat dst(cols, rows, 4, NsImage::CV_8U);

        const int srcStep = src.step();
        const unsigned char* sp = src.ptr<unsigned char>(0);
        unsigned char* dp = dst.data();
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
            NsProcess::VerifyResult& r = p->result;

            // ---- file level: streaming MD5 + byte diff scan ----
            NsProcess::CompareFiles(p->pathA, p->pathB, p->opts, &r,
                &p->progress, &p->cancel);

            // ---- pixel level: only when both images were loaded at spawn ----
            if (!p->cancel.load() && p->hasA && p->hasB &&
                !p->imgA.empty() && !p->imgB.empty())
            {
                NsImage::Mat ra = ToRgbaMat(p->imgA);
                NsImage::Mat rb = ToRgbaMat(p->imgB);
                if (!ra.empty() && !rb.empty())
                {
                    const size_t bytesA = (size_t)ra.step() * (size_t)ra.rows();
                    const size_t bytesB = (size_t)rb.step() * (size_t)rb.rows();
                    NsUtils::Md5::Digest(ra.data(), bytesA, r.pixelMd5A);
                    NsUtils::Md5::Digest(rb.data(), bytesB, r.pixelMd5B);

                    NsProcess::ConstImageBufferView va;
                    va.data = ra.data();
                    va.width = ra.cols();
                    va.height = ra.rows();
                    va.format = NsFormat::IMAGE_FORMAT_RGBA;
                    NsProcess::ConstImageBufferView vb;
                    vb.data = rb.data();
                    vb.width = rb.cols();
                    vb.height = rb.rows();
                    vb.format = NsFormat::IMAGE_FORMAT_RGBA;

                    NsProcess::ComparePixels(va, vb, 0, &r.pixelStats);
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

    void OpenCompareWindow(AppContext* APPCtx)
    {
        if (APPCtx == nullptr || APPCtx->compareCtx != nullptr)
            return;
        APPCtx->compareCtx = new CompareContext();
    }

    void CloseCompareWindow(AppContext* APPCtx)
    {
        if (APPCtx == nullptr || APPCtx->compareCtx == nullptr)
            return;
        CompareContext* cmp = (CompareContext*)APPCtx->compareCtx;
        CancelVerifyWorker(cmp);
        delete cmp;
        APPCtx->compareCtx = nullptr;
    }

    // ========================================================================
    // Rendering
    // ========================================================================

    static void RenderVerifyReport(CompareContext* cmp)
    {
        const NsProcess::VerifyResult& r = cmp->result;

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
                ImGui::TextUnformatted(NsUtils::Md5::ToHex(r.fileMd5A).c_str());
                if (ImGui::SmallButton(_T("Copy")))
                    ImGui::SetClipboardText(NsUtils::Md5::ToHex(r.fileMd5A).c_str());
                ImGui::PopID();
            }
            ImGui::TableNextColumn();
            {
                ImGui::PushID("md5B");
                ImGui::TextUnformatted(NsUtils::Md5::ToHex(r.fileMd5B).c_str());
                if (ImGui::SmallButton(_T("Copy")))
                    ImGui::SetClipboardText(NsUtils::Md5::ToHex(r.fileMd5B).c_str());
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
                ImGui::TextUnformatted(NsUtils::Md5::ToHex(r.pixelMd5A).c_str());
                if (ImGui::SmallButton(_T("Copy")))
                    ImGui::SetClipboardText(NsUtils::Md5::ToHex(r.pixelMd5A).c_str());
                ImGui::PopID();
                ImGui::TableNextColumn();
                ImGui::PushID("pmd5B");
                ImGui::TextUnformatted(NsUtils::Md5::ToHex(r.pixelMd5B).c_str());
                if (ImGui::SmallButton(_T("Copy")))
                    ImGui::SetClipboardText(NsUtils::Md5::ToHex(r.pixelMd5B).c_str());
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

            if (!r.diffSamples.empty())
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
                        const NsProcess::ByteDiffSample& s = r.diffSamples[i];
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
            const NsProcess::CompareStats& ps = r.pixelStats;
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

    void RenderCompareWindow(AppContext* APPCtx)
    {
        if (APPCtx == nullptr || APPCtx->compareCtx == nullptr)
            return;
        CompareContext* cmp = (CompareContext*)APPCtx->compareCtx;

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
                    SlotIsValid(APPCtx, cmp->slotA) && SlotIsValid(APPCtx, cmp->slotB))
                {
                    NsImage::Mat ia, ib;
                    std::string pa, pb;
                    bool la = false, lb = false;
                    if (QueryImageForCompare(APPCtx, cmp->slotA, &pa, &ia, &la) &&
                        QueryImageForCompare(APPCtx, cmp->slotB, &pb, &ib, &lb) &&
                        la && lb && !ia.empty() && !ib.empty())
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
            SlotIsValid(APPCtx, cmp->slotA) && SlotIsValid(APPCtx, cmp->slotB))
        {
            SpawnVerifyWorker(APPCtx, cmp);
        }

        // ------------------------------------------------------------------
        // Window
        // ------------------------------------------------------------------
        ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(vp->Size.x * 0.25f, vp->Size.y * 0.10f),
            ImGuiCond_Appearing);
        ImGui::SetNextWindowSize(ImVec2(vp->Size.x * 0.50f, vp->Size.y * 0.80f),
            ImGuiCond_Appearing);

        bool windowOpen = true;
        if (!ImGui::Begin(_T("Image Compare"), &windowOpen))
        {
            ImGui::End();
        }
        else
        {
            std::vector<CompareImageEntry> entries = QueryOpenImages(APPCtx);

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
                const bool canRun = SlotIsValid(APPCtx, cmp->slotA) &&
                    SlotIsValid(APPCtx, cmp->slotB);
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
            CloseCompareWindow(APPCtx);
    }

    // ========================================================================
    // Compare window data bridge — narrow access to ImageContext internals
    // (the full definition is private to app.cpp; compare.cpp only sees the
    // entries/snapshots below).
    // ========================================================================
    std::vector<CompareImageEntry> QueryOpenImages(AppContext* APPCtx)
    {
        std::vector<CompareImageEntry> list;
        for (std::size_t i = 0; i < APPCtx->imageBits.size(); ++i)
        {
            if (!APPCtx->imageBits.test(i))
                continue;
            ImageContext* imgCtx = APPCtx->imageContext[i];
            if (imgCtx == nullptr)
                continue;
            CompareImageEntry entry;
            entry.slot = (int)i;
            entry.imageID = imgCtx->imageID;
            entry.fileName = NsUtils::GetFileName(imgCtx->path);
            entry.loaded = imgCtx->hasImageLoaded;
            list.push_back(entry);
        }
        return list;
    }

    bool QueryImageForCompare(AppContext* APPCtx, int slot,
        std::string* outPath, NsImage::Mat* outImage, bool* outLoaded)
    {
        if (slot < 0 || slot >= MAX_IMAGE_WINDOW_COUNT)
            return false;
        if (!APPCtx->imageBits.test((std::size_t)slot))
            return false;
        ImageContext* imgCtx = APPCtx->imageContext[slot];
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
