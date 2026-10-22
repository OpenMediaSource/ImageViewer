// Image Compare window - tabbed hex comparison.
//
// Layout:
//   +-----------------------------------------------------------+
//   | Compare 1 | Compare 2 | ...                         [+]    |
//   | [Open A...] a.bin        [Open B...] b.bin                 |
//   | [Recompute] status                                        |
//   | +---------------------------+  +------------------------+  |
//   | |  pane A: hex              |  |  pane B: hex           |  |
//   | +---------------------------+  +------------------------+  |
//   | PSNR: xx.xx dB (MSE x.x)   A:WxH  B:WxH                   |
//   +-----------------------------------------------------------+
//
// Each tab owns an independent A/B pair. Both panes show the image's
// original-format bytes in a read-only hex editor; no image preview or GL
// texture is used. PSNR is still computed from the normalized 8-bit RGBA
// buffers decoded on the worker thread.
//
// Heavy work runs off the UI thread. The UI thread only pumps jobs, applies
// finished results and draws the hex editors.

#include "compare.h"

#include "imgui.h"
#include "i18n.h"

#include "image.h"
#include "imageformat.h"
#include "imageutils.h"
#include "imageeval.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"
#include "memoryEditor/imgui_memory_editor.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace Application
{
    // ========================================================================
    // Worker parameter block. Owned by a tab while running, or by the context's
    // retired queue after cancellation. The worker never deletes it.
    // ========================================================================
    struct PaneJob
    {
        std::string path;
        bool reuse = false;                 // reuse the pane's cached result
        bool loaded = false;                // file decoded successfully
        std::string error;                  // failure description
        int fmt = Format::IMAGE_FORMAT_NONE;

        Image::Mat ori;                     // original-format data (hex view)
        Image::Mat rgba;                    // normalized 8-bit RGBA (PSNR)
        int width = 0;
        int height = 0;
        size_t binarySize = 0;              // bytes shown in the hex editor
    };

    struct CompareJob
    {
        PaneJob a;
        PaneJob b;

        bool sizeMatch = false;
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
        std::string path;                   // selected file ("" = none)
        std::string error;                  // last load failure ("" = ok)
        int fmt = Format::IMAGE_FORMAT_NONE;
        Image::Mat ori;                     // original-format data (hex view)
        Image::Mat rgba;                    // normalized 8-bit RGBA (PSNR)
        int width = 0;
        int height = 0;
        size_t binarySize = 0;
        std::vector<char> pathBuf{ '\0' };  // read-only path field storage

        MemoryEditor mem;                   // independent read-only hex editor

        ImVec2 rectMin = ImVec2(0.0f, 0.0f);
        ImVec2 rectMax = ImVec2(0.0f, 0.0f);
        bool rectValid = false;             // pane was rendered at least once
        bool hexHovered = false;            // mouse is over this pane's hex area
        float prevScrollY = 0.0f;           // hex scroll position seen last frame
    };

    // ========================================================================
    // One compare tab
    // ========================================================================
    struct CompareTab
    {
        explicit CompareTab(uint64_t tabId) : id(tabId)
        {
            dialogKeyA = "CmpOpenFileA_" + std::to_string(id);
            dialogKeyB = "CmpOpenFileB_" + std::to_string(id);
            a.mem.ReadOnly = true;
            b.mem.ReadOnly = true;
        }

        uint64_t id = 0;
        std::string dialogKeyA;
        std::string dialogKeyB;

        ComparePane a;
        ComparePane b;

        bool valid = false;                 // both files loaded
        bool sizeMatch = false;
        bool psnrValid = false;
        double psnr = 0.0;
        double mse = 0.0;
        bool syncScroll = true;             // keep both hex panes aligned

        bool dirty = true;                  // sources changed - re-run worker
        CompareJob* job = nullptr;          // non-null while worker runs
        std::thread worker;
    };

    // ========================================================================
    // Compare window state (private; AppContext only holds an opaque pointer)
    // ========================================================================
    struct CompareContext
    {
        std::vector<std::unique_ptr<CompareTab>> tabs;
        uint64_t nextTabId = 1;
        uint64_t activeTabId = 0;
        uint64_t selectTabId = 0;           // select this tab when it appears

        // Cancelled jobs that are still inside a decode. Joining them on the
        // UI thread would freeze the window, so they are parked until done.
        struct Retired
        {
            std::thread thread;
            CompareJob* job = nullptr;
        };
        std::vector<Retired> retired;
    };

    // ========================================================================
    // Helpers
    // ========================================================================

    // Normalize a display Mat to tightly packed 8-bit RGBA. Gray/RGB are
    // expanded, alpha is forced to 0xFF. 4-channel input is cloned when the
    // source has padding. Returns an empty Mat for unsupported inputs.
    static Image::Mat ToRgbaMat(const Image::Mat& src)
    {
        if (src.Empty() || src.Depth() != Image::CV_8U)
            return Image::Mat();

        const int ch = src.Channels();
        if (ch == 4)
            return src.IsContinuous() ? src : src.Clone();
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
    static size_t BinarySize(const Image::Mat& ori, int fmt)
    {
        if (ori.Empty())
            return 0;

        int actualFmt = ori.Format();
        if (actualFmt == Format::IMAGE_FORMAT_NONE)
            actualFmt = fmt;

        if (actualFmt != Format::IMAGE_FORMAT_NONE)
        {
            unsigned int sz = Format::CalculateImageSize(
                (unsigned)ori.Cols(), (unsigned)ori.Rows(), actualFmt);
            if (sz != 0)
                return (size_t)sz;
        }
        return (size_t)ori.Step() * (size_t)ori.Rows();
    }

    static CompareTab* FindTab(CompareContext* cmp, uint64_t id)
    {
        for (std::unique_ptr<CompareTab>& tab : cmp->tabs)
            if (tab->id == id)
                return tab.get();
        return nullptr;
    }

    static CompareTab* ActiveTab(CompareContext* cmp)
    {
        CompareTab* tab = FindTab(cmp, cmp->activeTabId);
        if (tab != nullptr)
            return tab;
        return cmp->tabs.empty() ? nullptr : cmp->tabs.front().get();
    }

    static CompareTab* AddTab(CompareContext* cmp)
    {
        std::unique_ptr<CompareTab> tab =
            std::make_unique<CompareTab>(cmp->nextTabId++);
        CompareTab* raw = tab.get();
        cmp->tabs.push_back(std::move(tab));
        cmp->activeTabId = raw->id;
        cmp->selectTabId = raw->id;
        return raw;
    }

    static void ClearPaneResult(ComparePane& p)
    {
        p.ori = Image::Mat();
        p.rgba = Image::Mat();
        p.fmt = Format::IMAGE_FORMAT_NONE;
        p.error.clear();
        p.width = 0;
        p.height = 0;
        p.binarySize = 0;
    }

    static void ClearTabResult(CompareTab& tab)
    {
        tab.valid = false;
        tab.sizeMatch = false;
        tab.psnrValid = false;
        tab.psnr = 0.0;
        tab.mse = 0.0;
    }

    static bool HasPaneResult(const ComparePane& p)
    {
        return !p.path.empty() &&
            (!p.ori.Empty() || !p.rgba.Empty() || !p.error.empty());
    }

    // Stop the running worker. When wait is false the thread is parked in the
    // context's retired list so the UI never blocks on a long decode.
    static void CancelJob(CompareContext* cmp, CompareTab& tab, bool wait)
    {
        if (tab.job != nullptr)
            tab.job->cancel.store(true);

        if (tab.worker.joinable())
        {
            if (wait)
            {
                tab.worker.join();
                delete tab.job;
                tab.job = nullptr;
            }
            else
            {
                CompareContext::Retired retired;
                retired.thread = std::move(tab.worker);
                retired.job = tab.job;
                cmp->retired.push_back(std::move(retired));
                tab.job = nullptr;
            }
            return;
        }

        delete tab.job;
        tab.job = nullptr;
    }

    static void ReapRetired(CompareContext* cmp)
    {
        for (size_t i = 0; i < cmp->retired.size();)
        {
            CompareContext::Retired& retired = cmp->retired[i];
            if (retired.job != nullptr && !retired.job->done.load())
            {
                ++i;
                continue;
            }

            if (retired.thread.joinable())
                retired.thread.join();
            delete retired.job;
            cmp->retired.erase(cmp->retired.begin() + i);
        }
    }

    static void LoadPaneJob(PaneJob& p, const std::atomic<bool>& cancel)
    {
        if (p.reuse || p.path.empty() || cancel.load())
            return;

        Image::Mat display;
        Image::Mat ori;
        int fmt = Format::IMAGE_FORMAT_NONE;
        std::string error;

        if (!LoadImageFileForCompare(p.path, &display, &ori, &fmt, &error))
        {
            p.loaded = false;
            p.error = error.empty() ? std::string(_T("Load failed")) : error;
            p.fmt = fmt;
            p.ori = ori;
            p.binarySize = BinarySize(p.ori, p.fmt);
            return;
        }

        p.loaded = true;
        p.fmt = fmt;
        p.ori = ori.IsContinuous() ? ori : ori.Clone();
        p.binarySize = BinarySize(p.ori, p.fmt);
        p.rgba = ToRgbaMat(display);

        if (!p.rgba.Empty())
        {
            p.width = p.rgba.Cols();
            p.height = p.rgba.Rows();
        }
    }

    static void SpawnJob(CompareContext* cmp, CompareTab& tab)
    {
        CancelJob(cmp, tab, true);  // defensive; caller ensures idle

        CompareJob* job = new CompareJob();
        job->a.path = tab.a.path;
        job->b.path = tab.b.path;

        // Reuse a pane whose cached result is still valid. Its normalized RGBA
        // and original-format buffer are already in memory, so only the pane
        // whose path changed is decoded again. Failed loads are cached too.
        if (HasPaneResult(tab.a))
        {
            job->a.reuse = true;
            job->a.loaded = tab.a.error.empty();
            job->a.error = tab.a.error;
            job->a.fmt = tab.a.fmt;
            job->a.ori = tab.a.ori;
            job->a.rgba = tab.a.rgba;
            job->a.width = tab.a.width;
            job->a.height = tab.a.height;
            job->a.binarySize = tab.a.binarySize;
        }
        if (HasPaneResult(tab.b))
        {
            job->b.reuse = true;
            job->b.loaded = tab.b.error.empty();
            job->b.error = tab.b.error;
            job->b.fmt = tab.b.fmt;
            job->b.ori = tab.b.ori;
            job->b.rgba = tab.b.rgba;
            job->b.width = tab.b.width;
            job->b.height = tab.b.height;
            job->b.binarySize = tab.b.binarySize;
        }

        tab.job = job;
        tab.worker = std::thread([](CompareJob* p) {
            // ---- decode both files off the UI thread ----
            if (!p->a.reuse && !p->a.path.empty() && !p->cancel.load())
                LoadPaneJob(p->a, p->cancel);
            if (!p->b.reuse && !p->b.path.empty() && !p->cancel.load())
                LoadPaneJob(p->b, p->cancel);

            // ---- PSNR needs both panes, same dimensions and byte count ----
            if (!p->a.rgba.Empty() && !p->b.rgba.Empty() && !p->cancel.load())
            {
                const size_t bytesA =
                    (size_t)p->a.rgba.Step() * (size_t)p->a.rgba.Rows();
                const size_t bytesB =
                    (size_t)p->b.rgba.Step() * (size_t)p->b.rgba.Rows();

                if (p->a.width == p->b.width &&
                    p->a.height == p->b.height &&
                    bytesA == bytesB && bytesA > 0)
                {
                    p->sizeMatch = true;
                    double mse = 0.0;
                    const double psnr = ImageUtils::CalcPSNR(
                        p->a.rgba.Data(), p->b.rgba.Data(), bytesA, &mse);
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
        }, job);

        tab.dirty = false;
    }

    static void ApplyPane(ComparePane& pane, const PaneJob& job)
    {
        pane.ori = job.ori;
        pane.rgba = job.rgba;
        pane.fmt = job.fmt;
        pane.width = job.width;
        pane.height = job.height;
        pane.binarySize = job.binarySize;
        pane.error = job.loaded ? std::string() : job.error;
    }

    static void ReapJob(CompareContext* cmp, CompareTab& tab)
    {
        if (tab.job == nullptr || !tab.job->done.load())
            return;

        if (tab.worker.joinable())
            tab.worker.join();

        CompareJob* job = tab.job;
        if (!job->cancel.load())
        {
            ApplyPane(tab.a, job->a);
            ApplyPane(tab.b, job->b);

            tab.valid = job->a.loaded && job->b.loaded;
            tab.sizeMatch = job->sizeMatch;
            tab.psnrValid = job->psnrValid;
            tab.psnr = job->psnr;
            tab.mse = job->mse;
        }

        delete job;
        tab.job = nullptr;
    }

    static void PumpTab(CompareContext* cmp, CompareTab& tab)
    {
        ReapJob(cmp, tab);
        if (tab.job == nullptr && tab.dirty &&
            (!tab.a.path.empty() || !tab.b.path.empty()))
        {
            SpawnJob(cmp, tab);
        }
    }

    // Keep the pane's path and its read-only field buffer in sync.
    static void SetPanePath(ComparePane& pane, const std::string& path)
    {
        pane.path = path;
        pane.pathBuf.assign(path.c_str(), path.c_str() + path.size() + 1);
    }

    // Assign a file to a pane and invalidate any cached result.
    static void SetPaneFile(CompareContext* cmp, CompareTab& tab,
        ComparePane& pane, const std::string& path)
    {
        CancelJob(cmp, tab, false);  // park: do not block on the old decode
        SetPanePath(pane, path);
        ClearPaneResult(pane);
        ClearTabResult(tab);
        tab.dirty = true;
    }

    static void RenderDialogs(CompareContext* cmp)
    {
        ImVec2 vpSize = ImGui::GetMainViewport()->Size;
        if (vpSize.x <= 0.0f || vpSize.y <= 0.0f)
            vpSize = ImGui::GetIO().DisplaySize;

        ImVec2 dialogSize(vpSize.x * 0.65f, vpSize.y * 0.65f);
        if (dialogSize.x < 320.0f)
            dialogSize.x = 320.0f;
        if (dialogSize.y < 240.0f)
            dialogSize.y = 240.0f;

        for (std::unique_ptr<CompareTab>& tabPtr : cmp->tabs)
        {
            CompareTab& tab = *tabPtr;

            if (ImGuiFileDialog::Instance()->IsOpened(tab.dialogKeyA))
                ImGui::SetNextWindowSize(dialogSize, ImGuiCond_FirstUseEver);
            if (ImGuiFileDialog::Instance()->Display(tab.dialogKeyA))
            {
                if (ImGuiFileDialog::Instance()->IsOk())
                    SetPaneFile(cmp, tab, tab.a,
                        ImGuiFileDialog::Instance()->GetFilePathName());
                ImGuiFileDialog::Instance()->Close();
            }

            if (ImGuiFileDialog::Instance()->IsOpened(tab.dialogKeyB))
                ImGui::SetNextWindowSize(dialogSize, ImGuiCond_FirstUseEver);
            if (ImGuiFileDialog::Instance()->Display(tab.dialogKeyB))
            {
                if (ImGuiFileDialog::Instance()->IsOk())
                    SetPaneFile(cmp, tab, tab.b,
                        ImGuiFileDialog::Instance()->GetFilePathName());
                ImGuiFileDialog::Instance()->Close();
            }
        }
    }

    // ========================================================================
    // Rendering helpers
    // ========================================================================
    static bool PaneReady(const ComparePane& p)
    {
        return !p.path.empty();
    }

    static bool PaneHasHex(const ComparePane& p)
    {
        return p.error.empty() && !p.ori.Empty() && p.binarySize > 0;
    }

    static bool RectContains(const ImVec2& min, const ImVec2& max,
        const ImVec2& p)
    {
        return p.x >= min.x && p.x < max.x && p.y >= min.y && p.y < max.y;
    }

    static void RenderHexPane(const char* childId, ComparePane& pane,
        const ImVec2& size)
    {
        ImGui::BeginChild(childId, size, true);

        pane.rectMin = ImGui::GetWindowPos();
        pane.rectMax = ImVec2(pane.rectMin.x + ImGui::GetWindowSize().x,
            pane.rectMin.y + ImGui::GetWindowSize().y);
        pane.rectValid = true;

        if (!pane.error.empty())
        {
            ImGui::TextColored(ImVec4(0.90f, 0.35f, 0.30f, 1.0f), "%s",
                pane.error.c_str());
        }
        else if (PaneHasHex(pane))
        {
            pane.mem.DrawContents(pane.ori.Data(), pane.binarySize);
        }
        else
        {
            ImGui::TextUnformatted(_T("No data"));
        }

        pane.hexHovered = ImGui::IsWindowHovered(
            ImGuiHoveredFlags_ChildWindows |
            ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);

        ImGui::EndChild();
    }

    static void RenderBottomLine(const CompareTab& tab)
    {
        const ImVec4 colWarn(0.90f, 0.75f, 0.20f, 1.0f);

        ImGui::Separator();
        if (tab.job != nullptr)
        {
            ImGui::TextUnformatted(_T("PSNR: computing..."));
            return;
        }
        if (!tab.valid)
        {
            ImGui::TextUnformatted(_T("PSNR: -"));
            return;
        }
        if (tab.psnrValid)
        {
            ImGui::Text("PSNR: %.2f dB  (MSE %.6g)   A:%dx%d  B:%dx%d",
                tab.psnr, tab.mse, tab.a.width, tab.a.height,
                tab.b.width, tab.b.height);
            return;
        }
        if (tab.a.rgba.Empty() || tab.b.rgba.Empty())
        {
            ImGui::TextUnformatted(_T("PSNR: N/A (image not loaded)"));
        }
        else if (!tab.sizeMatch)
        {
            ImGui::TextColored(colWarn,
                _T("PSNR: N/A (dimensions differ: %dx%d vs %dx%d)"),
                tab.a.width, tab.a.height, tab.b.width, tab.b.height);
        }
        else
        {
            ImGui::TextUnformatted(_T("PSNR: N/A (unsupported pixel depth)"));
        }
    }

    static void RenderPathField(ComparePane& pane, const char* id)
    {
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint(id, _T("no file selected"),
            pane.pathBuf.data(), pane.pathBuf.size(),
            ImGuiInputTextFlags_ReadOnly | ImGuiInputTextFlags_ElideLeft);
        if (!pane.path.empty() && ImGui::IsItemHovered() && !ImGui::IsItemActive())
            ImGui::SetTooltip("%s", pane.path.c_str());
    }

    static void RenderTab(CompareContext* cmp, CompareTab& tab)
    {
        ImGui::PushID((int)tab.id);

        // ---- A file picker ----
        if (ImGui::Button(_T("Open A...")))
        {
            IGFD::FileDialogConfig config;
            config.path = ".";
            config.countSelectionMax = 1;
            ImGuiFileDialog::Instance()->OpenDialog(tab.dialogKeyA,
                _T("Open Image A"), ".*", config);
        }
        ImGui::SameLine();
        RenderPathField(tab.a, "##pathA");
        // ---- B file picker ----
        if (ImGui::Button(_T("Open B...")))
        {
            IGFD::FileDialogConfig config;
            config.path = ".";
            config.countSelectionMax = 1;
            ImGuiFileDialog::Instance()->OpenDialog(tab.dialogKeyB,
                _T("Open Image B"), ".*", config);
        }
        ImGui::SameLine();
        RenderPathField(tab.b, "##pathB");

        // ---- actions ----
        const bool canRun = PaneReady(tab.a) && PaneReady(tab.b);
        if (!canRun)
            ImGui::BeginDisabled();
        if (ImGui::Button(_T("Recompute")))
        {
            CancelJob(cmp, tab, false);
            ClearPaneResult(tab.a);
            ClearPaneResult(tab.b);
            ClearTabResult(tab);
            tab.dirty = true;
        }
        if (!canRun)
            ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Checkbox(_T("Sync scroll"), &tab.syncScroll) && tab.syncScroll)
        {
            if (PaneHasHex(tab.a) && PaneHasHex(tab.b))
                tab.b.mem.SetScrollY(tab.a.mem.LastScrollY);
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(tab.valid ? _T("Results below")
            : _T("Select two images to compare"));

        // ---- two hex panes (bottom line reserved) ----
        const float bottomH = ImGui::GetTextLineHeightWithSpacing() +
            ImGui::GetStyle().ItemSpacing.y;
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        float paneH = avail.y - bottomH;
        if (paneH < 50.0f)
            paneH = 50.0f;
        float paneW = (avail.x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        if (paneW < 1.0f)
            paneW = 1.0f;

        RenderHexPane("##hexA", tab.a, ImVec2(paneW, paneH));
        ImGui::SameLine();
        RenderHexPane("##hexB", tab.b, ImVec2(paneW, paneH));

        if (tab.syncScroll && PaneHasHex(tab.a) && PaneHasHex(tab.b))
        {
            const float aY = tab.a.mem.LastScrollY;
            const float bY = tab.b.mem.LastScrollY;
            const bool aScrolled = std::fabs(aY - tab.a.prevScrollY) > 0.5f;
            const bool bScrolled = std::fabs(bY - tab.b.prevScrollY) > 0.5f;
            if (tab.a.hexHovered && aScrolled)
                tab.b.mem.SetScrollY(aY);
            else if (tab.b.hexHovered && bScrolled)
                tab.a.mem.SetScrollY(bY);
            tab.a.prevScrollY = aY;
            tab.b.prevScrollY = bY;
        }
        else
        {
            tab.a.prevScrollY = tab.a.mem.LastScrollY;
            tab.b.prevScrollY = tab.b.mem.LastScrollY;
        }

        // ---- bottom PSNR line ----
        RenderBottomLine(tab);

        ImGui::PopID();
    }

    // ========================================================================
    // Lifecycle
    // ========================================================================

    void OpenCompareWindow(AppContext* appCtx)
    {
        if (appCtx == nullptr || appCtx->compareCtx != nullptr)
            return;

        CompareContext* cmp = new CompareContext();
        AddTab(cmp);
        appCtx->compareCtx = cmp;
    }

    static void DestroyTab(CompareContext* cmp, uint64_t id)
    {
        CompareTab* tab = FindTab(cmp, id);
        if (tab == nullptr)
            return;

        CancelJob(cmp, *tab, false);

        if (ImGuiFileDialog::Instance()->IsOpened(tab->dialogKeyA) ||
            ImGuiFileDialog::Instance()->IsOpened(tab->dialogKeyB))
        {
            ImGuiFileDialog::Instance()->Close();
        }

        const uint64_t closedId = tab->id;
        cmp->tabs.erase(
            std::remove_if(cmp->tabs.begin(), cmp->tabs.end(),
                [closedId](const std::unique_ptr<CompareTab>& t) {
                    return t->id == closedId;
                }),
            cmp->tabs.end());

        if (cmp->activeTabId == closedId)
            cmp->activeTabId = 0;

        if (cmp->tabs.empty())
            AddTab(cmp);
    }

    void CloseCompareWindow(AppContext* appCtx)
    {
        if (appCtx == nullptr || appCtx->compareCtx == nullptr)
            return;

        CompareContext* cmp = (CompareContext*)appCtx->compareCtx;

        for (std::unique_ptr<CompareTab>& tab : cmp->tabs)
            CancelJob(cmp, *tab, true);

        for (CompareContext::Retired& retired : cmp->retired)
        {
            if (retired.thread.joinable())
                retired.thread.join();
            delete retired.job;
        }
        cmp->retired.clear();

        // Close any file dialog the compare window may have opened.
        ImGuiFileDialog::Instance()->Close();

        cmp->tabs.clear();
        delete cmp;
        appCtx->compareCtx = nullptr;
    }

    // ========================================================================
    // Per-frame rendering
    // ========================================================================

    void RenderCompareWindow(AppContext* appCtx)
    {
        if (appCtx == nullptr || appCtx->compareCtx == nullptr)
            return;

        CompareContext* cmp = (CompareContext*)appCtx->compareCtx;

        // File dialogs must be displayed every frame while open.
        RenderDialogs(cmp);

        // Poll all tabs, including inactive ones, so background loads finish
        // even if the user switches away immediately.
        ReapRetired(cmp);
        for (std::unique_ptr<CompareTab>& tab : cmp->tabs)
            PumpTab(cmp, *tab);

        if (cmp->tabs.empty())
            AddTab(cmp);

        // Full-area window under the main menu bar, so the Mode menu stays
        // reachable to leave Compare Mode.
        ImGuiViewport* vp = ImGui::GetMainViewport();
        const float menuBarH = ImGui::GetFrameHeight();
        ImGui::SetNextWindowPos(ImVec2(0, menuBarH), ImGuiCond_Always);
        ImGui::SetNextWindowSize(
            ImVec2(vp->Size.x, vp->Size.y - menuBarH), ImGuiCond_Always);

        char winBuf[64];
        snprintf(winBuf, sizeof(winBuf), "%s##compare", _T("Image Compare"));
        bool windowOpen = true;
        const ImGuiWindowFlags winFlags = ImGuiWindowFlags_NoResize
            | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse
            | ImGuiWindowFlags_NoSavedSettings;

        if (!ImGui::Begin(winBuf, &windowOpen, winFlags))
        {
            ImGui::End();
        }
        else
        {
            std::vector<uint64_t> closeIds;

            if (ImGui::BeginTabBar("CompareTabBar",
                ImGuiTabBarFlags_Reorderable))
            {
                for (std::unique_ptr<CompareTab>& tabPtr : cmp->tabs)
                {
                    CompareTab& tab = *tabPtr;
                    char label[64];
                    snprintf(label, sizeof(label),
                        "Compare %llu##cmp_tab_%llu",
                        (unsigned long long)tab.id,
                        (unsigned long long)tab.id);

                    ImGuiTabItemFlags flags = 0;
                    if (cmp->selectTabId == tab.id)
                        flags |= ImGuiTabItemFlags_SetSelected;

                    bool open = true;
                    if (ImGui::BeginTabItem(label, &open, flags))
                    {
                        cmp->activeTabId = tab.id;
                        RenderTab(cmp, tab);
                        ImGui::EndTabItem();
                    }
                    if (!open)
                        closeIds.push_back(tab.id);
                }

                // The "+" must be submitted inside the tab bar; Trailing keeps
                // it at the right edge after all regular tabs.
                cmp->selectTabId = 0;
                if (ImGui::TabItemButton("+", ImGuiTabItemFlags_Trailing))
                    AddTab(cmp);
            }
            ImGui::EndTabBar();

            for (uint64_t id : closeIds)
                DestroyTab(cmp, id);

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
        CompareTab* tab = ActiveTab(cmp);
        if (tab == nullptr)
            return false;

        // One file - the pane under the cursor. Two or more - A then B.
        if (files.size() >= 2)
        {
            SetPaneFile(cmp, *tab, tab->a, files[0]);
            SetPaneFile(cmp, *tab, tab->b, files[1]);
            return true;
        }

        const ImVec2 mouse = ImGui::GetIO().MousePos;
        ComparePane* target = &tab->a;

        if (tab->a.rectValid && tab->b.rectValid)
        {
            if (RectContains(tab->a.rectMin, tab->a.rectMax, mouse))
                target = &tab->a;
            else if (RectContains(tab->b.rectMin, tab->b.rectMax, mouse))
                target = &tab->b;
            else
            {
                const float midX = ImGui::GetMainViewport()->Pos.x +
                    ImGui::GetMainViewport()->Size.x * 0.5f;
                target = (mouse.x >= midX) ? &tab->b : &tab->a;
            }
        }
        else
        {
            const float midX = ImGui::GetMainViewport()->Pos.x +
                ImGui::GetMainViewport()->Size.x * 0.5f;
            target = (mouse.x >= midX) ? &tab->b : &tab->a;
        }

        SetPaneFile(cmp, *tab, *target, files[0]);
        return true;
    }
} // namespace Application
