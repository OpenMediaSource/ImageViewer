// Image Compare window - side-by-side viewer.
//
// Layout:
//   +-----------------------------------------------------------+
//   | [Open A...] path-a.txt      [Open B...] path-b.txt         |
//   | [ ] Binary(A)  [ ] Binary(B)         [Recompute] status    |
//   | +---------------------------+  +------------------------+  |
//   | |  pane A: image OR hex     |  |  pane B: image OR hex  |  |
//   | +---------------------------+  +------------------------+  |
//   | PSNR: xx.xx dB (MSE x.x)   A:WxH  B:WxH                   |
//   +-----------------------------------------------------------+
//
// Each pane loads its own image file (file picker or drag-and-drop) and
// toggles independently between the decoded image and the binary of the
// image's original-format data. The bottom line shows the PSNR computed from
// the two normalized 8-bit RGBA buffers.
//
// Only existing ImageViewLib interfaces are used: ImageUtils::CalcPSNR and
// the Image::Mat accessors. Heavy work runs on a single worker thread; the
// UI thread only spawns/polls/reaps it and performs the OpenGL upload.

#include "compare.h"

#include "imgui.h"
#include "i18n.h"

#include "image.h"
#include "imageformat.h"
#include "imageutils.h"
#include "imageeval.h"
#include "image_gl.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"
#include "memoryEditor/imgui_memory_editor.h"
#include "zoomableImage/imgui_zoomable_image.h"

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
    // deletes it - the UI thread reaps it after `done` is observed).
    // ========================================================================
    struct CompareWorker
    {
        std::string pathA;                  // value copies of the pane paths
        std::string pathB;
        bool skipA = false;                 // pane result reused (path unchanged)
        bool skipB = false;

        Image::Mat displayA;                // decoded display Mats (RGBA)
        Image::Mat displayB;
        Image::Mat oriA;                    // original-format data (hex view)
        Image::Mat oriB;
        int fmtA = Format::IMAGE_FORMAT_NONE;
        int fmtB = Format::IMAGE_FORMAT_NONE;
        bool okA = false;                   // file decoded successfully
        bool okB = false;
        std::string errA;                   // failure description
        std::string errB;

        Image::Mat rgbaA;                   // normalized 8-bit RGBA
        Image::Mat rgbaB;

        int wA = 0, hA = 0, wB = 0, hB = 0;
        bool sizeMatch = false;             // same dimensions - PSNR possible
        bool psnrValid = false;
        double psnr = 0.0;
        double mse = 0.0;

        std::atomic<bool> done{ false };
        std::atomic<bool> cancel{ false };
    };

    // ========================================================================
    // Per-pane state
    // ========================================================================
    struct ComparePane
    {
        bool showBinary = false;            // checkbox: hex instead of image
        std::string path;                   // selected file ("" = none)
        std::string error;                  // last load failure ("" = ok)
        int fmt = Format::IMAGE_FORMAT_NONE;
        Image::Mat rgba;                    // normalized 8-bit RGBA (image)
        Image::Mat ori;                     // original-format data (binary)
        GLuint tex = 0;                     // GL texture for this pane
        bool texValid = false;
        ImGuiImage::State zoom;             // pan/zoom state for the image
    };

    // ========================================================================
    // Compare window state (private; AppContext only holds an opaque pointer)
    // ========================================================================
    struct CompareContext
    {
        ComparePane a;
        ComparePane b;

        bool valid = false;                 // a result has been produced
        bool sizeMatch = false;
        bool psnrValid = false;
        double psnr = 0.0;
        double mse = 0.0;
        int wA = 0, hA = 0, wB = 0, hB = 0;

        bool dirty = true;                  // sources changed - re-run worker
        CompareWorker* wp = nullptr;        // non-null while worker runs
        std::thread worker;

        // Cancelled workers that are still inside a decode. Joining them in
        // SetPaneFile would freeze the UI for the whole decode, so they are
        // parked and reaped once their done flag is set.
        struct Retired
        {
            std::thread thread;
            CompareWorker* params = nullptr;
        };
        std::vector<Retired> retired;

        MemoryEditor memA;                  // independent hex editors
        MemoryEditor memB;
    };

    static const char* kDialogA = "CmpOpenFileA";
    static const char* kDialogB = "CmpOpenFileB";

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
        const unsigned char* sp = src.ptr<unsigned char>(0);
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

    // Byte size of a pane's original-format buffer (for the hex view).
    static size_t BinarySize(const ComparePane& p)
    {
        if (p.ori.Empty())
            return 0;
        int fmt = p.ori.Format();
        if (fmt == Format::IMAGE_FORMAT_NONE)
            fmt = p.fmt;
        if (fmt != Format::IMAGE_FORMAT_NONE)
        {
            unsigned int sz = Format::CalculateImageSize(
                (unsigned)p.ori.Cols(), (unsigned)p.ori.Rows(), fmt);
            if (sz != 0)
                return (size_t)sz;
        }
        return (size_t)p.ori.Step() * (size_t)p.ori.Rows();
    }

    // Stop the running worker. It may be inside a long decode, so instead of
    // joining (which would block the UI thread) the worker is detached from
    // the active slot and parked until its done flag is observed.
    static void CancelWorker(CompareContext* cmp, bool wait)
    {
        if (cmp->wp != nullptr)
            cmp->wp->cancel.store(true);
        if (cmp->worker.joinable())
        {
            if (wait)
            {
                cmp->worker.join();
            }
            else
            {
                CompareContext::Retired r;
                r.thread = std::move(cmp->worker);
                r.params = cmp->wp;
                cmp->retired.push_back(std::move(r));
                cmp->wp = nullptr;
                return;
            }
        }
        if (cmp->wp != nullptr)
        {
            delete cmp->wp;
            cmp->wp = nullptr;
        }
    }

    // Reap parked workers whose decode has finished.
    static void ReapRetired(CompareContext* cmp)
    {
        for (size_t i = 0; i < cmp->retired.size();)
        {
            CompareContext::Retired& r = cmp->retired[i];
            if (r.params != nullptr && !r.params->done.load())
            {
                ++i;
                continue;
            }
            if (r.thread.joinable())
                r.thread.join();
            delete r.params;
            cmp->retired.erase(cmp->retired.begin() + i);
        }
    }

    static void ClearPaneResult(ComparePane& p)
    {
        p.rgba = Image::Mat();
        p.ori = Image::Mat();
        p.fmt = Format::IMAGE_FORMAT_NONE;
        p.error.clear();
        p.texValid = false;     // texture id is kept for reuse
    }

    static void SpawnWorker(CompareContext* cmp)
    {
        CancelWorker(cmp, true);  // defensive; caller already ensures idle

        auto* wp = new CompareWorker();
        wp->pathA = cmp->a.path;
        wp->pathB = cmp->b.path;

        // Reuse the pane that did not change: its normalized RGBA and
        // original-format buffer are already in memory, so only the pane
        // whose path changed is decoded again. A pane that failed keeps its
        // error cached the same way.
        if (!cmp->a.path.empty() && (!cmp->a.rgba.Empty() || !cmp->a.error.empty()))
        {
            wp->skipA = true;
            wp->okA = cmp->a.error.empty();
            wp->rgbaA = cmp->a.rgba;
            wp->oriA = cmp->a.ori;
            wp->fmtA = cmp->a.fmt;
            wp->errA = cmp->a.error;
        }
        if (!cmp->b.path.empty() && (!cmp->b.rgba.Empty() || !cmp->b.error.empty()))
        {
            wp->skipB = true;
            wp->okB = cmp->b.error.empty();
            wp->rgbaB = cmp->b.rgba;
            wp->oriB = cmp->b.ori;
            wp->fmtB = cmp->b.fmt;
            wp->errB = cmp->b.error;
        }

        cmp->wp = wp;
        cmp->worker = std::thread([](CompareWorker* p) {
            // ---- decode both files off the UI thread ----
            if (!p->skipA && !p->pathA.empty() && !p->cancel.load())
            {
                p->okA = LoadImageFileForCompare(p->pathA, &p->displayA,
                    &p->oriA, &p->fmtA, &p->errA);
            }
            if (!p->skipB && !p->pathB.empty() && !p->cancel.load())
            {
                p->okB = LoadImageFileForCompare(p->pathB, &p->displayB,
                    &p->oriB, &p->fmtB, &p->errB);
            }

            // ---- normalize each freshly decoded pane (preview works with
            // one file). Skipped panes already carry their normalized data.
            if (!p->skipA && p->okA && !p->cancel.load())
            {
                p->rgbaA = ToRgbaMat(p->displayA);
                p->displayA = Image::Mat();     // release the intermediate
            }
            if (!p->skipB && p->okB && !p->cancel.load())
            {
                p->rgbaB = ToRgbaMat(p->displayB);
                p->displayB = Image::Mat();
            }

            if (!p->rgbaA.Empty())
            {
                p->wA = p->rgbaA.Cols(); p->hA = p->rgbaA.Rows();
            }
            if (!p->rgbaB.Empty())
            {
                p->wB = p->rgbaB.Cols(); p->hB = p->rgbaB.Rows();
            }

            // ---- PSNR needs both panes, same dimensions, same byte count ----
            if (!p->rgbaA.Empty() && !p->rgbaB.Empty() && !p->cancel.load())
            {
                const size_t bytesA =
                    (size_t)p->rgbaA.Step() * (size_t)p->rgbaA.Rows();
                const size_t bytesB =
                    (size_t)p->rgbaB.Step() * (size_t)p->rgbaB.Rows();

                if (p->wA == p->wB && p->hA == p->hB && bytesA == bytesB &&
                    bytesA > 0)
                {
                    p->sizeMatch = true;
                    double mse = 0.0;
                    const double psnr = ImageUtils::CalcPSNR(
                        p->rgbaA.Data(), p->rgbaB.Data(), bytesA, &mse);
                    if (psnr >= 0.0)        // +inf on identical, -1 invalid
                    {
                        p->psnr = psnr;
                        p->mse = mse;
                        p->psnrValid = true;
                    }
                }
            }
            p->done.store(true);
            // NOTE: p is NOT deleted here - the UI thread reaps it.
        }, wp);

        cmp->dirty = false;
    }

    // Assign a file to a pane and invalidate any cached result.
    static void SetPaneFile(CompareContext* cmp, ComparePane& p,
        const std::string& path)
    {
        CancelWorker(cmp, false);   // park: do not block on the old decode
        p.path = path;
        ClearPaneResult(p);
        cmp->valid = false;
        cmp->dirty = true;
    }

    // ========================================================================
    // Lifecycle
    // ========================================================================

    void OpenCompareWindow(AppContext* appCtx)
    {
        if (appCtx == nullptr || appCtx->compareCtx != nullptr)
            return;
        CompareContext* cmp = new CompareContext();
        // The hex view is a read-only inspection of the decoded buffer.
        cmp->memA.ReadOnly = true;
        cmp->memB.ReadOnly = true;
        appCtx->compareCtx = cmp;
    }

    void CloseCompareWindow(AppContext* appCtx)
    {
        if (appCtx == nullptr || appCtx->compareCtx == nullptr)
            return;
        CompareContext* cmp = (CompareContext*)appCtx->compareCtx;
        CancelWorker(cmp, true);
        for (CompareContext::Retired& r : cmp->retired)
        {
            if (r.thread.joinable())
                r.thread.join();
            delete r.params;
        }
        cmp->retired.clear();

        // Close any file dialog this window opened.
        if (ImGuiFileDialog::Instance()->IsOpened(kDialogA) ||
            ImGuiFileDialog::Instance()->IsOpened(kDialogB))
            ImGuiFileDialog::Instance()->Close();

        GLTexture::Delete(cmp->a.tex);
        GLTexture::Delete(cmp->b.tex);
        delete cmp;
        appCtx->compareCtx = nullptr;
    }

    // ========================================================================
    // Rendering
    // ========================================================================

    static void EnsureTexture(ComparePane& p)
    {
        if (p.texValid || p.rgba.Empty() || p.rgba.Channels() != 4)
            return;
        if (!p.rgba.IsContinuous())
            p.rgba = p.rgba.Clone();    // GL upload reads tightly packed rows
        if (p.rgba.Empty())
            return;
        p.tex = GLTexture::UploadImage(p.rgba, p.tex, nullptr, nullptr);
        p.texValid = (p.tex != 0);
    }

    // Draw the content of one pane; the caller owns the enclosing child.
    static void RenderPane(ComparePane& p, MemoryEditor& mem)
    {
        if (!p.error.empty())
        {
            ImGui::TextColored(ImVec4(0.90f, 0.35f, 0.30f, 1.0f), "%s",
                p.error.c_str());
            return;
        }

        if (p.showBinary)
        {
            if (!p.ori.Empty())
            {
                mem.DrawContents(p.ori.Data(), BinarySize(p));
            }
            else
            {
                ImGui::TextUnformatted(_T("No data"));
            }
        }
        else
        {
            EnsureTexture(p);
            if (p.texValid)
            {
                p.zoom.textureSize =
                    ImVec2((float)p.rgba.Cols(), (float)p.rgba.Rows());
                ImGuiImage::Zoomable(p.tex, ImGui::GetContentRegionAvail(),
                    &p.zoom);
            }
            else
            {
                ImGui::TextUnformatted(_T("No image"));
            }
        }
    }

    static void RenderBottomLine(CompareContext* cmp)
    {
        const ImVec4 colWarn(0.90f, 0.75f, 0.20f, 1.0f);

        ImGui::Separator();
        if (cmp->wp != nullptr)
        {
            ImGui::TextUnformatted(_T("PSNR: computing..."));
            return;
        }
        if (!cmp->valid)
        {
            ImGui::TextUnformatted(_T("PSNR: -"));
            return;
        }
        if (cmp->psnrValid)
        {
            ImGui::Text("PSNR: %.2f dB  (MSE %.6g)   A:%dx%d  B:%dx%d",
                cmp->psnr, cmp->mse, cmp->wA, cmp->hA, cmp->wB, cmp->hB);
            return;
        }
        if (cmp->a.rgba.Empty() || cmp->b.rgba.Empty())
        {
            ImGui::TextUnformatted(_T("PSNR: N/A (image not loaded)"));
        }
        else if (!cmp->sizeMatch)
        {
            ImGui::TextColored(colWarn,
                _T("PSNR: N/A (dimensions differ: %dx%d vs %dx%d)"),
                cmp->wA, cmp->hA, cmp->wB, cmp->hB);
        }
        else
        {
            ImGui::TextUnformatted(_T("PSNR: N/A (unsupported pixel depth)"));
        }
    }

    // Poll a finished worker and move its results into the panes.
    static void ReapWorker(CompareContext* cmp)
    {
        if (cmp->wp == nullptr || !cmp->wp->done.load())
            return;
        if (cmp->worker.joinable())
            cmp->worker.join();

        if (!cmp->wp->cancel.load())
        {
            CompareWorker* w = cmp->wp;

            cmp->a.rgba = w->rgbaA;
            cmp->a.ori = w->oriA;
            cmp->a.fmt = w->fmtA;
            cmp->a.error = w->okA ? std::string() : w->errA;
            if (!w->skipA)
            {
                cmp->a.texValid = false;    // new pixels - re-upload
                cmp->a.zoom = ImGuiImage::State();
            }

            cmp->b.rgba = w->rgbaB;
            cmp->b.ori = w->oriB;
            cmp->b.fmt = w->fmtB;
            cmp->b.error = w->okB ? std::string() : w->errB;
            if (!w->skipB)
            {
                cmp->b.texValid = false;
                cmp->b.zoom = ImGuiImage::State();
            }

            // A comparison result only exists when both files decoded; a
            // single file still previews in its pane.
            cmp->valid = w->okA && w->okB;
            cmp->sizeMatch = w->sizeMatch;
            cmp->psnrValid = w->psnrValid;
            cmp->psnr = w->psnr;
            cmp->mse = w->mse;
            cmp->wA = w->wA; cmp->hA = w->hA;
            cmp->wB = w->wB; cmp->hB = w->hB;
        }

        delete cmp->wp;
        cmp->wp = nullptr;
    }

    // A pane can be compared once it has a selected file.
    static bool PaneReady(const ComparePane& p)
    {
        return !p.path.empty();
    }

    static std::string FileLabel(const std::string& path)
    {
        if (path.empty())
            return std::string("(") + _T("no file selected") + ")";
        return ImageUtils::GetFileName(path);
    }

    void RenderCompareWindow(AppContext* appCtx)
    {
        if (appCtx == nullptr || appCtx->compareCtx == nullptr)
            return;
        CompareContext* cmp = (CompareContext*)appCtx->compareCtx;

        // ------------------------------------------------------------------
        // File dialogs (must be Display()ed every frame while open).
        // SetNextWindowSize is only armed when the dialog is actually open:
        // Display() returns early for a non-active key without calling Begin,
        // which would leak the pending size onto the next window.
        // ------------------------------------------------------------------
        const ImVec2 vpSize = ImGui::GetMainViewport()->Size;
        ImVec2 dialogSize(vpSize.x * 0.65f, vpSize.y * 0.65f);
        if (ImGuiFileDialog::Instance()->IsOpened(kDialogA))
            ImGui::SetNextWindowSize(dialogSize, ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display(kDialogA))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
                SetPaneFile(cmp, cmp->a,
                    ImGuiFileDialog::Instance()->GetFilePathName());
            ImGuiFileDialog::Instance()->Close();
        }
        if (ImGuiFileDialog::Instance()->IsOpened(kDialogB))
            ImGui::SetNextWindowSize(dialogSize, ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display(kDialogB))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
                SetPaneFile(cmp, cmp->b,
                    ImGuiFileDialog::Instance()->GetFilePathName());
            ImGuiFileDialog::Instance()->Close();
        }

        // ------------------------------------------------------------------
        // Poll a finished worker.
        // ------------------------------------------------------------------
        ReapRetired(cmp);
        ReapWorker(cmp);

        // ------------------------------------------------------------------
        // Auto-run when sources changed. Running with a single file is
        // allowed so the pane previews immediately; PSNR needs both.
        // ------------------------------------------------------------------
        if (cmp->wp == nullptr && cmp->dirty &&
            (PaneReady(cmp->a) || PaneReady(cmp->b)))
        {
            SpawnWorker(cmp);
        }

        // ------------------------------------------------------------------
        // Window — full-area under the main menu bar, like Convert Mode, so
        // the Mode menu stays reachable to leave Compare Mode.
        // ------------------------------------------------------------------
        ImGuiViewport* vp = ImGui::GetMainViewport();
        const float menuBarH = ImGui::GetFrameHeight();
        ImGui::SetNextWindowPos(ImVec2(0, menuBarH), ImGuiCond_Always);
        ImGui::SetNextWindowSize(
            ImVec2(vp->Size.x, vp->Size.y - menuBarH), ImGuiCond_Always);

        char winBuf[64];
        snprintf(winBuf, sizeof(winBuf), "%s##compare", _T("Image Compare"));
        bool windowOpen = true;
        // Keep the title bar so the [x] still means "leave Compare Mode".
        const ImGuiWindowFlags winFlags = ImGuiWindowFlags_NoResize
            | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse
            | ImGuiWindowFlags_NoSavedSettings;
        if (!ImGui::Begin(winBuf, &windowOpen, winFlags))
        {
            ImGui::End();
        }
        else
        {
            // ---- A file picker ----
            if (ImGui::Button(_T("Open A...")))
            {
                IGFD::FileDialogConfig config;
                config.path = ".";
                config.countSelectionMax = 1;
                ImGuiFileDialog::Instance()->OpenDialog(kDialogA,
                    _T("Open Image A"), ".*", config);
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(FileLabel(cmp->a.path).c_str());
            if (!cmp->a.path.empty() && ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", cmp->a.path.c_str());

            // ---- B file picker ----
            if (ImGui::Button(_T("Open B...")))
            {
                IGFD::FileDialogConfig config;
                config.path = ".";
                config.countSelectionMax = 1;
                ImGuiFileDialog::Instance()->OpenDialog(kDialogB,
                    _T("Open Image B"), ".*", config);
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(FileLabel(cmp->b.path).c_str());
            if (!cmp->b.path.empty() && ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", cmp->b.path.c_str());

            // ---- per-pane display options ----
            ImGui::Checkbox(_T("Binary(A)"), &cmp->a.showBinary);
            ImGui::SameLine();
            ImGui::Checkbox(_T("Binary(B)"), &cmp->b.showBinary);

            ImGui::SameLine();
            const bool canRun = PaneReady(cmp->a) && PaneReady(cmp->b);
            if (!canRun)
                ImGui::BeginDisabled();
            if (ImGui::Button(_T("Recompute")))
            {
                CancelWorker(cmp, false);
                ClearPaneResult(cmp->a);
                ClearPaneResult(cmp->b);
                cmp->valid = false;
                cmp->dirty = true;
            }
            if (!canRun)
                ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::TextUnformatted(cmp->valid ? _T("Results below")
                : _T("Select two images to compare"));

            // ---- two panes (bottom line reserved) ----
            const float bottomH = ImGui::GetTextLineHeightWithSpacing() +
                ImGui::GetStyle().ItemSpacing.y;
            ImVec2 avail = ImGui::GetContentRegionAvail();
            float paneH = avail.y - bottomH;
            if (paneH < 50.0f)
                paneH = 50.0f;
            const float paneW =
                (avail.x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;

            ImGui::BeginChild("##paneA", ImVec2(paneW, paneH), true);
            RenderPane(cmp->a, cmp->memA);
            ImGui::EndChild();
            ImGui::SameLine();
            ImGui::BeginChild("##paneB", ImVec2(paneW, paneH), true);
            RenderPane(cmp->b, cmp->memB);
            ImGui::EndChild();

            // ---- bottom PSNR line ----
            RenderBottomLine(cmp);

            ImGui::End();
        }

        if (!windowOpen)
        {
            // The mode branch re-opens the window every frame, so closing it
            // via the [x] means "leave Compare Mode".
            appCtx->currentMode = MODE_VIEWER;
            CloseCompareWindow(appCtx);
        }
    }

    // ========================================================================
    // Drag-and-drop bridge
    // ========================================================================
    bool HandleCompareDrop(AppContext* appCtx,
        const std::vector<std::string>& filePaths)
    {
        if (appCtx == nullptr || appCtx->compareCtx == nullptr)
            return false;
        if (appCtx->currentMode != MODE_COMPARE)
            return false;

        std::vector<std::string> files;
        files.reserve(filePaths.size());
        for (const std::string& path : filePaths)
            if (!path.empty())
                files.push_back(path);
        if (files.empty())
            return false;

        CompareContext* cmp = (CompareContext*)appCtx->compareCtx;

        // One file - the pane under the cursor. Two or more - A then B.
        if (files.size() >= 2)
        {
            SetPaneFile(cmp, cmp->a, files[0]);
            SetPaneFile(cmp, cmp->b, files[1]);
            return true;
        }

        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const float midX = ImGui::GetMainViewport()->Pos.x +
            ImGui::GetMainViewport()->Size.x * 0.5f;
        ComparePane& target = (mouse.x >= midX) ? cmp->b : cmp->a;
        SetPaneFile(cmp, target, files[0]);
        return true;
    }
} // namespace Application
