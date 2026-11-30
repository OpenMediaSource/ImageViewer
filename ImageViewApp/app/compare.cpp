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
//   | PSNR: xx.xx dB (MSE x.x)  MD5 A: <hex>  MD5 B: <hex>       |
//   +-----------------------------------------------------------+
//
// Each tab owns an independent A/B pair and offers two sub-views:
//   - Hex:   both panes show the raw file bytes in a read-only hex editor, so
//            unknown/raw files can always be compared. The left pane (A) is
//            the reference and never changes; the right pane (B) highlights
//            every byte that differs from A (and extra bytes beyond A's
//            length), toggled with the "Highlight differences" checkbox.
//   - Image: the left pane shows the original reference image (A); the right
//            pane shows the compared image (B) or, when toggled, the absolute
//            per-channel difference |A-B| (RGB, alpha forced opaque). The
//            difference requires two same-size, decodable images. Normal (file)
//            image formats decode automatically; native/raw pixel formats
//            (YUV/RGB/GRAY/BAYER dumps) expose inline width/height/format
//            controls on the file-input row so they can be decoded and
//            compared too.
// When both files can be probed and decoded, PSNR plus the difference
// statistics (MaxDiff/MeanDiff) are computed from the normalized 8-bit RGBA
// buffers on the worker thread; decode failure does not hide the hex view.
// The raw file MD5 (bytes on disk) is always reported per pane so
// byte-identical files are easy to spot.
//
// Heavy work runs off the UI thread. The UI thread only pumps jobs, applies
// finished results, uploads textures and draws the editors/images.

#include "compare.h"

#include "imgui.h"
#include "file_dialog_utils.h"
#include "i18n.h"

#include "image.h"
#include "imageformat.h"
#include "imageutils.h"
#include "imageeval.h"
#include "image_gl.h"
#include "format_scope.h"

#include "zoomableImage/imgui_zoomable_image.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"
#include "memoryEditor/imgui_memory_editor.h"
#include "imGuiNotify/imgui_notify.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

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
        bool fileLoaded = false;            // raw bytes read successfully
        std::string error;                  // file read failure description

        std::vector<unsigned char> bytes;   // raw file bytes (hex view)
        std::string md5;                    // MD5 of the raw file bytes
        Image::Mat rgba;                    // decoded RGBA (PSNR, optional)
        int width = 0;
        int height = 0;

        // Native/raw pixel format settings (snapshot from the pane). When
        // nativeFormat is true the worker decodes with these manual values.
        bool nativeFormat = false;
        int manualWidth = 0;
        int manualHeight = 0;
        int manualFormat = Format::IMAGE_FORMAT_NV12;
        unsigned long fileSize = 0;
        std::string imageNotice;            // image-view message on failure/wait
    };

    struct CompareJob
    {
        PaneJob a;
        PaneJob b;

        bool sizeMatch = false;
        bool psnrValid = false;
        double psnr = 0.0;
        double mse = 0.0;

        // Absolute difference image (|A-B|, RGBA opaque) for the image view.
        Image::Mat diff;
        bool diffValid = false;
        int diffMax = 0;                    // max |A-B| over R/G/B (0..255)
        double diffMean = 0.0;              // mean |A-B| over R/G/B

        std::atomic<bool> done{ false };
        std::atomic<bool> cancel{ false };
    };

    // ========================================================================
    // Per-pane state
    // ========================================================================
    struct ComparePane
    {
        std::string path;                   // selected file ("" = none)
        std::string error;                  // file read failure ("" = ok)
        bool fileLoaded = false;            // raw bytes available
        std::vector<unsigned char> bytes;   // raw file bytes (hex view)
        std::string md5;                    // MD5 of the raw file bytes
        Image::Mat rgba;                    // decoded RGBA (PSNR, optional)
        int width = 0;
        int height = 0;

        // ---- native/raw pixel format settings (manual decode) ----
        bool nativeFormat = false;          // needs manual width/height/format
        int probedFormat = Format::IMAGE_FORMAT_NONE;
        unsigned long fileSize = 0;
        int manualWidth = 0;
        int manualHeight = 0;
        int manualFormat = Format::IMAGE_FORMAT_NV12;
        int formatScope = FORMAT_SCOPE_YUV; // format picker family filter
        bool manualValid = false;           // size check passed
        std::string imageNotice;            // image-view message (wait/error)
        bool imageStale = false;            // decoded result must be recomputed

        std::vector<char> pathBuf{ '\0' };  // read-only path field storage

        MemoryEditor mem;                   // independent read-only hex editor

        GLuint textureId = 0;               // GL texture for rgba (image view)
        ImGuiImage::State zoom;             // per-pane zoom/pan state (image view)

        ImVec2 rectMin = ImVec2(0.0f, 0.0f);
        ImVec2 rectMax = ImVec2(0.0f, 0.0f);
        bool rectValid = false;             // pane was rendered at least once
        bool hexHovered = false;            // mouse is over this pane's hex area
        bool pathFieldActive = false;       // path field has keyboard focus
        float prevScrollY = 0.0f;           // hex scroll position seen last frame
    };

    // ========================================================================
    // Diff highlight for the right (B) pane.
    // The left pane (A) is the reference and never changes. Pane B asks this
    // callback for a background color of every visible byte; bytes that differ
    // from A (or lie beyond A's length) are highlighted. A pointer to A's byte
    // vector is stored, not its raw data, so reloads stay valid automatically.
    // ========================================================================
    struct HexDiffContext
    {
        const std::vector<unsigned char>* ref = nullptr;  // pane A raw bytes
        ImU32 color = 0;                                  // diff highlight color
    };

    static ImU32 HexDiffBgColor(const ImU8* mem, size_t off, void* user_data)
    {
        HexDiffContext* ctx = (HexDiffContext*)user_data;
        if (ctx == nullptr || ctx->ref == nullptr || ctx->ref->empty())
            return 0;                                     // A not loaded: no highlight

        const std::vector<unsigned char>& ref = *ctx->ref;
        if (off >= ref.size() || mem[off] != ref[off])
            return ctx->color;                            // differs or extra byte in B
        return 0;                                         // identical
    }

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

            // Pane B highlights bytes that differ from the left reference (A).
            diffCtx.ref = &a.bytes;
            diffCtx.color = IM_COL32(235, 80, 80, 110);
            b.mem.BgColorFn = &HexDiffBgColor;
            b.mem.UserData = &diffCtx;
        }

        uint64_t id = 0;
        std::string dialogKeyA;
        std::string dialogKeyB;

        ComparePane a;
        ComparePane b;

        HexDiffContext diffCtx;             // highlight context for pane B

        // ---- view mode ----
        enum ViewMode { VIEW_HEX, VIEW_IMAGE };
        ViewMode viewMode = VIEW_IMAGE;     // default: image comparison
        bool showDiff = false;              // right pane: show |A-B| instead of B

        // ---- absolute difference image (image view) ----
        Image::Mat diff;                    // |A-B| RGBA opaque
        bool diffValid = false;
        int diffMax = 0;                    // max |A-B| over R/G/B
        double diffMean = 0.0;              // mean |A-B| over R/G/B
        GLuint diffTextureId = 0;           // GL texture for diff

        bool valid = false;                 // both files loaded
        bool sizeMatch = false;
        bool psnrValid = false;
        double psnr = 0.0;
        double mse = 0.0;
        bool syncScroll = true;             // keep both hex panes aligned
        bool syncZoom = true;               // keep both image panes' zoom/pan aligned
        bool highlightDiff = true;          // highlight differing bytes in pane B
        int focusPane = 0;                  // 0 = A, 1 = B (paste/copy target)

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

    // Absolute per-channel difference |A-B| of two normalized RGBA(8U) buffers.
    // Only R/G/B are compared; the result alpha is forced to 0xFF so the diff
    // image is always opaque. Also reports the maximum and mean absolute
    // difference across those three channels (0..255). Returns an empty Mat
    // when the inputs cannot be subtracted (empty, wrong depth/channels or
    // mismatched dimensions).
    static Image::Mat MakeAbsDiffRgba(const Image::Mat& a, const Image::Mat& b,
        int* outMax, double* outMean)
    {
        if (outMax != nullptr)
            *outMax = 0;
        if (outMean != nullptr)
            *outMean = 0.0;

        if (a.Empty() || b.Empty())
            return Image::Mat();
        if (a.Depth() != Image::CV_8U || b.Depth() != Image::CV_8U)
            return Image::Mat();
        if (a.Channels() != 4 || b.Channels() != 4)
            return Image::Mat();
        if (a.Cols() != b.Cols() || a.Rows() != b.Rows())
            return Image::Mat();

        const int w = a.Cols();
        const int h = a.Rows();
        Image::Mat dst(w, h, 4, Image::CV_8U);

        int maxDiff = 0;
        unsigned long long sumDiff = 0;
        for (int r = 0; r < h; ++r)
        {
            const unsigned char* pa = a.ptr<unsigned char>(r);
            const unsigned char* pb = b.ptr<unsigned char>(r);
            unsigned char* pd = dst.Data() + (size_t)r * (size_t)dst.Step();
            for (int x = 0; x < w; ++x)
            {
                const unsigned char* sa = pa + (size_t)x * 4;
                const unsigned char* sb = pb + (size_t)x * 4;
                unsigned char* d = pd + (size_t)x * 4;
                for (int c = 0; c < 3; ++c)
                {
                    const int diff = (sa[c] > sb[c]) ? (sa[c] - sb[c])
                        : (sb[c] - sa[c]);
                    d[c] = (unsigned char)diff;
                    sumDiff += (unsigned long long)diff;
                    if (diff > maxDiff)
                        maxDiff = diff;
                }
                d[3] = 0xFF;
            }
        }

        if (outMax != nullptr)
            *outMax = maxDiff;
        if (outMean != nullptr)
        {
            const unsigned long long count =
                (unsigned long long)w * (unsigned long long)h * 3ull;
            *outMean = count > 0 ? (double)sumDiff / (double)count : 0.0;
        }
        return dst;
    }

    // Read the complete file exactly as stored on disk.  The hex view must
    // not depend on image probing/decoding, so unknown or headerless files can
    // always be compared byte-for-byte.
    static bool ReadFileBytes(const std::string& path,
        std::vector<unsigned char>& bytes, std::string& error)
    {
        bytes.clear();
        error.clear();

        std::ifstream file(path.c_str(), std::ios::binary | std::ios::ate);
        if (!file)
        {
            error = _T("Failed to open file");
            return false;
        }

        const std::streamoff size = file.tellg();
        if (size < 0)
        {
            error = _T("Failed to read file size");
            return false;
        }

        file.seekg(0, std::ios::beg);
        if (size > 0)
        {
            bytes.resize(static_cast<size_t>(size));
            if (!file.read(reinterpret_cast<char*>(bytes.data()), size))
            {
                bytes.clear();
                error = _T("Failed to read file");
                return false;
            }
        }
        return true;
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
        // Clears the decoded/loaded result but preserves the native-format
        // manual settings so Recompute can reuse them for the same file.
        GLTexture::Delete(p.textureId);
        p.fileLoaded = false;
        p.bytes.clear();
        p.md5.clear();
        p.rgba = Image::Mat();
        p.error.clear();
        p.width = 0;
        p.height = 0;
        p.imageNotice.clear();
        p.imageStale = false;
    }

    // Reset the manual native-format settings (used when a new file is picked).
    static void ResetPaneManualSettings(ComparePane& p)
    {
        p.nativeFormat = false;
        p.probedFormat = Format::IMAGE_FORMAT_NONE;
        p.fileSize = 0;
        p.manualWidth = 0;
        p.manualHeight = 0;
        p.manualFormat = Format::IMAGE_FORMAT_NV12;
        p.formatScope = FORMAT_SCOPE_YUV;
        p.manualValid = false;
        p.imageNotice.clear();
        p.imageStale = false;
    }

    static void ClearTabResult(CompareTab& tab)
    {
        GLTexture::Delete(tab.diffTextureId);
        tab.diff = Image::Mat();
        tab.diffValid = false;
        tab.diffMax = 0;
        tab.diffMean = 0.0;
        tab.valid = false;
        tab.sizeMatch = false;
        tab.psnrValid = false;
        tab.psnr = 0.0;
        tab.mse = 0.0;
    }

    static bool HasPaneResult(const ComparePane& p)
    {
        return !p.path.empty() &&
            (p.fileLoaded || !p.rgba.Empty() || !p.error.empty());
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

    // Native-format size check (defined after the loading helpers below).
    static bool ValidateNativeSize(int w, int h, int format,
        unsigned long fileSize, unsigned int* outExpected);

    static void LoadPaneJob(PaneJob& p, const std::atomic<bool>& cancel)
    {
        if (p.reuse || p.path.empty() || cancel.load())
            return;

        // Hex view: raw bytes are independent of image probing.  A file that
        // fails to decode can still be compared byte-for-byte.
        std::string readError;
        if (!ReadFileBytes(p.path, p.bytes, readError))
        {
            p.fileLoaded = false;
            p.error = readError.empty() ? std::string(_T("Load failed"))
                : readError;
            return;
        }
        p.fileLoaded = true;

        // MD5 covers the raw bytes as stored on disk (what the hex view shows),
        // so two panes with the same digest are byte-for-byte identical.
        p.md5 = ImageUtils::GetImageMD5(
            p.bytes.empty() ? nullptr : p.bytes.data(), p.bytes.size());

        if (cancel.load())
            return;

        // Image comparison (view/PSNR/diff) needs decoded RGBA. Normal file
        // formats are decoded automatically; native/raw pixel formats use the
        // pane's manual width/height/format (set in the image view).
        if (p.nativeFormat)
        {
            unsigned int expected = 0;
            if (!ValidateNativeSize(p.manualWidth, p.manualHeight,
                    p.manualFormat, p.fileSize, &expected))
            {
                p.imageNotice = _T(
                    "Set width/height/format to view this native format.");
                return;
            }

            Image::Mat display;
            std::string loadError;
            if (!LoadImageFileForCompare(p.path, p.manualWidth, p.manualHeight,
                    p.manualFormat, p.fileSize, &display, NULL, NULL,
                    &loadError))
            {
                p.imageNotice = loadError.empty()
                    ? std::string(_T("Load failed")) : loadError;
                return;
            }

            p.rgba = ToRgbaMat(display);
            if (p.rgba.Empty())
            {
                p.imageNotice = _T("Decoded image is not displayable.");
                return;
            }
            p.width = p.rgba.Cols();
            p.height = p.rgba.Rows();
            return;
        }

        // Normal (file) format: auto-decode as before.
        Image::Mat display;
        std::string loadError;
        if (!LoadImageFileForCompare(p.path, &display, NULL, NULL, &loadError))
        {
            p.imageNotice = loadError;
            return;
        }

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

        // Always snapshot the native-format manual settings so the worker can
        // decode a stale pane with the user's latest values.
        job->a.nativeFormat = tab.a.nativeFormat;
        job->a.manualWidth = tab.a.manualWidth;
        job->a.manualHeight = tab.a.manualHeight;
        job->a.manualFormat = tab.a.manualFormat;
        job->a.fileSize = tab.a.fileSize;
        job->b.nativeFormat = tab.b.nativeFormat;
        job->b.manualWidth = tab.b.manualWidth;
        job->b.manualHeight = tab.b.manualHeight;
        job->b.manualFormat = tab.b.manualFormat;
        job->b.fileSize = tab.b.fileSize;

        // Reuse a pane whose cached result is still valid and has not been
        // marked stale by a native-format settings change. Its normalized RGBA
        // is already in memory, so only the changed pane is decoded again.
        if (HasPaneResult(tab.a) && !tab.a.imageStale)
        {
            job->a.reuse = true;
            job->a.fileLoaded = tab.a.fileLoaded;
            job->a.error = tab.a.error;
            job->a.bytes = tab.a.bytes;
            job->a.md5 = tab.a.md5;
            job->a.rgba = tab.a.rgba;
            job->a.width = tab.a.width;
            job->a.height = tab.a.height;
            job->a.imageNotice = tab.a.imageNotice;
        }
        if (HasPaneResult(tab.b) && !tab.b.imageStale)
        {
            job->b.reuse = true;
            job->b.fileLoaded = tab.b.fileLoaded;
            job->b.error = tab.b.error;
            job->b.bytes = tab.b.bytes;
            job->b.md5 = tab.b.md5;
            job->b.rgba = tab.b.rgba;
            job->b.width = tab.b.width;
            job->b.height = tab.b.height;
            job->b.imageNotice = tab.b.imageNotice;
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

                    // ---- absolute difference image + statistics ----
                    p->diff = MakeAbsDiffRgba(p->a.rgba, p->b.rgba,
                        &p->diffMax, &p->diffMean);
                    p->diffValid = !p->diff.Empty();
                }
            }

            p->done.store(true);
            // NOTE: p is NOT deleted here - the UI thread reaps it.
        }, job);

        tab.dirty = false;
    }

    static void ApplyPane(ComparePane& pane, PaneJob& job)
    {
        pane.fileLoaded = job.fileLoaded;
        GLTexture::Delete(pane.textureId);  // rgba may change: rebuild texture
        pane.bytes = std::move(job.bytes);
        pane.md5 = std::move(job.md5);
        pane.rgba = job.rgba;
        pane.width = job.width;
        pane.height = job.height;
        pane.error = job.error;
        pane.imageNotice = std::move(job.imageNotice);
        pane.imageStale = false;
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

            GLTexture::Delete(tab.diffTextureId);  // diff may change: rebuild
            tab.diff = std::move(job->diff);
            tab.diffValid = job->diffValid;
            tab.diffMax = job->diffMax;
            tab.diffMean = job->diffMean;

            tab.valid = job->a.fileLoaded && job->b.fileLoaded;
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

    // Native-format size check: expected byte count for w*h*format vs the file
    // size (0 = unknown, skip the check). Reports the expected size.
    static bool ValidateNativeSize(int w, int h, int format,
        unsigned long fileSize, unsigned int* outExpected)
    {
        const unsigned int expected = (w > 0 && h > 0)
            ? Format::CalculateImageSize((unsigned int)w, (unsigned int)h, format)
            : 0u;
        if (outExpected != nullptr)
            *outExpected = expected;
        if (w <= 0 || h <= 0 || expected == 0)
            return false;
        return fileSize == 0 || (unsigned long)expected == fileSize;
    }

    // Map a lowercase file extension (no dot) to the format that advertises
    // it. Canonical format names win over secondary aliases, so e.g. "yuv"
    // resolves to IMAGE_FORMAT_YUV rather than an arbitrary YUV variant.
    // Returns IMAGE_FORMAT_NONE when the extension is unknown.
    static int FormatForExtension(const std::string& extension)
    {
        if (extension.empty())
            return Format::IMAGE_FORMAT_NONE;

        static const std::map<std::string, int> s_extToFormat = [] {
            std::map<std::string, int> map;
            for (int f : Format::QuerySupportFormats())
            {
                std::string canonical = Format::MapFormatToString(f);
                std::transform(canonical.begin(), canonical.end(),
                    canonical.begin(),
                    [](unsigned char c) { return (char)std::tolower(c); });
                for (const std::string& ext : Format::GetExtensionsFromFormat(f))
                {
                    if (ext.empty())
                        continue;
                    auto it = map.find(ext);
                    if (it == map.end() || ext == canonical)
                        map[ext] = f;
                }
            }
            return map;
        }();

        auto it = s_extToFormat.find(extension);
        return it == s_extToFormat.end()
            ? Format::IMAGE_FORMAT_NONE : it->second;
    }

    // Probe the pane's file to decide normal vs native format and seed the
    // manual width/height/format controls for native formats.
    static void InitPaneFormatSettings(ComparePane& pane)
    {
        int w = 0, h = 0, ch = 0;
        int fmt = Format::IMAGE_FORMAT_NONE;
        unsigned long sz = 0;
        const bool probed =
            (Image::ImProbe(pane.path, w, h, ch, fmt, sz) == 0);
        pane.fileSize = sz;
        pane.probedFormat = probed ? fmt : Format::IMAGE_FORMAT_NONE;

        // Content heuristics can misidentify a raw pixel dump as a normal
        // image (e.g. TGA/PXM false positives). Only auto-decode when the
        // extension AND the content probe agree on a normal image format;
        // native/unknown extensions always keep the manual controls.
        const int extFmt =
            FormatForExtension(ImageUtils::GetFileExtension(pane.path));
        const bool extIsNormal = (extFmt != Format::IMAGE_FORMAT_NONE)
            && Format::IsNormalFormat(extFmt);

        if (extIsNormal && probed && Format::IsNormalFormat(fmt))
        {
            pane.nativeFormat = false;
            return;
        }

        pane.nativeFormat = true;
        int seed = Format::IMAGE_FORMAT_NV12;
        if (probed && fmt != Format::IMAGE_FORMAT_NONE
            && !Format::IsNormalFormat(fmt))
        {
            seed = fmt;                       // explicit native probe result
        }
        else if (!extIsNormal && extFmt != Format::IMAGE_FORMAT_NONE)
        {
            seed = extFmt;                    // extension hint (nv12/rgba/...)
        }
        pane.manualFormat = seed;
        pane.manualWidth = 0;
        pane.manualHeight = 0;
        pane.formatScope = FormatScopeForFormat(pane.manualFormat);
        pane.manualValid = false;
        pane.imageNotice = _T(
            "Set width/height/format to view this native format.");
    }

    // Assign a file to a pane and invalidate any cached result.
    static void SetPaneFile(CompareContext* cmp, CompareTab& tab,
        ComparePane& pane, const std::string& path)
    {
        CancelJob(cmp, tab, false);  // park: do not block on the old decode
        SetPanePath(pane, path);
        ClearPaneResult(pane);
        ResetPaneManualSettings(pane);
        if (!path.empty())
            InitPaneFormatSettings(pane);
        ClearTabResult(tab);
        tab.dirty = true;
    }

    // Re-decode a native-format pane after its manual width/height/format
    // changed. Preserves the raw bytes path (worker re-reads them) but drops
    // the stale decoded image so the new settings take effect.
    static void ApplyNativeSettings(CompareContext* cmp, CompareTab& tab,
        ComparePane& pane)
    {
        unsigned int expected = 0;
        pane.manualValid = ValidateNativeSize(pane.manualWidth, pane.manualHeight,
            pane.manualFormat, pane.fileSize, &expected);

        CancelJob(cmp, tab, false);
        ClearPaneResult(pane);   // keeps manual fields, clears decoded result

        if (!pane.manualValid)
        {
            if (pane.manualWidth <= 0 || pane.manualHeight <= 0)
            {
                pane.imageNotice = _T(
                    "Set width/height/format to view this native format.");
            }
            else if (expected == 0)
            {
                pane.imageNotice = _T(
                    "Unsupported size for the selected format.");
            }
            else
            {
                char buf[160];
                std::snprintf(buf, sizeof(buf),
                    "Size mismatch: expected %u bytes, file %lu bytes",
                    expected, pane.fileSize);
                pane.imageNotice = buf;
            }
        }

        ClearTabResult(tab);
        pane.imageStale = true;
        tab.dirty = true;
    }

    static void CompareNotice(const char* content, ImGuiToastType type)
    {
        ImGuiToast toast(type, 600);
        toast.set_content("%s", content);
        ImGui::InsertNotification(toast);
    }

    // ========================================================================
    // Path clipboard helpers (copy / paste)
    // ========================================================================

    static bool IsExistingFile(const std::string& path)
    {
        if (path.empty() || IsDirectoryPath(path))
            return false;
        std::ifstream file(path.c_str(), std::ios::binary);
        return file.good();
    }

    static std::string TrimPath(std::string text)
    {
        auto isSpace = [](unsigned char c) {
            return c == ' ' || c == '\t' || c == '\r' || c == '\n';
        };

        auto trim = [&text, &isSpace]() {
            size_t begin = 0;
            while (begin < text.size() && isSpace((unsigned char)text[begin]))
                ++begin;
            size_t end = text.size();
            while (end > begin && isSpace((unsigned char)text[end - 1]))
                --end;
            text = text.substr(begin, end - begin);
        };

        trim();
        if (text.size() >= 2 &&
            ((text.front() == '"' && text.back() == '"') ||
             (text.front() == '\'' && text.back() == '\'')))
        {
            text = text.substr(1, text.size() - 2);
            trim();
        }
        return text;
    }

    static void SplitClipboardLines(const char* text,
        std::vector<std::string>& paths)
    {
        if (text == nullptr)
            return;

        std::string current;
        for (const char* p = text;; ++p)
        {
            if (*p == '\0' || *p == '\n' || *p == '\r')
            {
                const std::string path = TrimPath(current);
                if (!path.empty())
                    paths.push_back(path);
                current.clear();
                if (*p == '\0')
                    break;
            }
            else
            {
                current.push_back(*p);
            }
        }
    }

#ifdef _WIN32
    static std::string WideToUtf8(const wchar_t* wide)
    {
        if (wide == nullptr)
            return std::string();

        const int len = WideCharToMultiByte(CP_UTF8, 0, wide, -1,
            nullptr, 0, nullptr, nullptr);
        if (len <= 0)
            return std::string();

        std::string utf8((size_t)len, '\0');
        WideCharToMultiByte(CP_UTF8, 0, wide, -1, &utf8[0], len,
            nullptr, nullptr);
        if (!utf8.empty() && utf8.back() == '\0')
            utf8.pop_back();
        return utf8;
    }

    // Read file paths placed on the clipboard by Explorer (CF_HDROP).
    static bool ReadClipboardFileList(std::vector<std::string>& paths)
    {
        if (!OpenClipboard(nullptr))
            return false;

        bool ok = false;
        HANDLE handle = GetClipboardData(CF_HDROP);
        if (handle != nullptr)
        {
            HDROP drop = (HDROP)handle;
            const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
            for (UINT i = 0; i < count; ++i)
            {
                const UINT len = DragQueryFileW(drop, i, nullptr, 0);
                if (len == 0)
                    continue;

                std::wstring wide((size_t)len + 1, L'\0');
                if (DragQueryFileW(drop, i, &wide[0], len + 1) == 0)
                    continue;

                const std::string path = WideToUtf8(wide.c_str());
                if (!path.empty())
                    paths.push_back(path);
            }
            ok = !paths.empty();
        }
        CloseClipboard();
        return ok;
    }
#endif

    static void ReadClipboardPaths(std::vector<std::string>& paths)
    {
        paths.clear();
#ifdef _WIN32
        // Explorer copies files as CF_HDROP (no text), so prefer it.
        if (ReadClipboardFileList(paths))
            return;
#endif
        SplitClipboardLines(ImGui::GetClipboardText(), paths);
    }

    // Paste clipboard paths into the active tab. One path goes to target; two
    // or more fill A and B in order.
    static void PasteClipboardPaths(CompareContext* cmp, CompareTab& tab,
        ComparePane* target)
    {
        std::vector<std::string> paths;
        ReadClipboardPaths(paths);

        std::vector<std::string> valid;
        valid.reserve(paths.size());
        for (const std::string& path : paths)
            if (IsExistingFile(path))
                valid.push_back(path);

        if (valid.empty())
        {
            CompareNotice(_T("Clipboard has no valid file path"),
                ImGuiToastType_Warning);
            return;
        }

        if (valid.size() >= 2)
        {
            SetPaneFile(cmp, tab, tab.a, valid[0]);
            SetPaneFile(cmp, tab, tab.b, valid[1]);
            return;
        }

        if (target != nullptr)
            SetPaneFile(cmp, tab, *target, valid[0]);
    }

    static void RenderDialogs(CompareContext* cmp)
    {
        for (std::unique_ptr<CompareTab>& tabPtr : cmp->tabs)
        {
            CompareTab& tab = *tabPtr;

            if (ImGuiFileDialog::Instance()->IsOpened(tab.dialogKeyA))
                ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                    ImGuiCond_FirstUseEver);
            if (ImGuiFileDialog::Instance()->Display(tab.dialogKeyA,
                    ImGuiWindowFlags_NoCollapse,
                    Application::FileDialogMinSize()))
            {
                if (ImGuiFileDialog::Instance()->IsOk())
                    SetPaneFile(cmp, tab, tab.a,
                        ImGuiFileDialog::Instance()->GetFilePathName());
                ImGuiFileDialog::Instance()->Close();
            }

            if (ImGuiFileDialog::Instance()->IsOpened(tab.dialogKeyB))
                ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                    ImGuiCond_FirstUseEver);
            if (ImGuiFileDialog::Instance()->Display(tab.dialogKeyB,
                    ImGuiWindowFlags_NoCollapse,
                    Application::FileDialogMinSize()))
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
        return p.fileLoaded && !p.bytes.empty();
    }

    static bool RectContains(const ImVec2& min, const ImVec2& max,
        const ImVec2& p)
    {
        return p.x >= min.x && p.x < max.x && p.y >= min.y && p.y < max.y;
    }

    static ComparePane* PaneUnderPoint(CompareTab& tab, float x, float y)
    {
        const ImVec2 point(x, y);
        if (tab.a.rectValid && RectContains(tab.a.rectMin, tab.a.rectMax, point))
            return &tab.a;
        if (tab.b.rectValid && RectContains(tab.b.rectMin, tab.b.rectMax, point))
            return &tab.b;
        return nullptr;
    }

    static ComparePane* TargetPane(CompareTab& tab)
    {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        if (ComparePane* hovered = PaneUnderPoint(tab, mouse.x, mouse.y))
            return hovered;
        return (tab.focusPane == 1) ? &tab.b : &tab.a;
    }

    // Ctrl+C copies the target pane path; Ctrl+V loads clipboard paths into
    // the compare panes. Works on the active tab only.
    static void HandlePathShortcuts(CompareContext* cmp, CompareTab& tab,
        bool aFieldActive, bool bFieldActive)
    {
        if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
            return;

        // Do not steal keys from a hex byte editor. The read-only path fields
        // may still be focused: Ctrl+V there loads a file instead of editing.
        const ImGuiIO& io = ImGui::GetIO();
        if (io.WantTextInput && !aFieldActive && !bFieldActive)
            return;

        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C))
        {
            ComparePane* target = TargetPane(tab);
            if (target != nullptr && !target->path.empty())
            {
                ImGui::SetClipboardText(target->path.c_str());
                CompareNotice(_T("Path copied to clipboard"),
                    ImGuiToastType_Success);
            }
        }

        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_V))
        {
            ComparePane* target = TargetPane(tab);
            PasteClipboardPaths(cmp, tab, target);
            if (target == &tab.b)
                tab.focusPane = 1;
            else
                tab.focusPane = 0;
        }
    }

    static void RenderHexPane(const char* childId, ComparePane& pane,
        const ImVec2& size, bool focused)
    {
        if (focused)
            ImGui::PushStyleColor(ImGuiCol_Border,
                ImVec4(0.30f, 0.60f, 1.00f, 1.00f));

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
            pane.mem.DrawContents(pane.bytes.data(), pane.bytes.size());
        }
        else if (pane.path.empty())
        {
            ImGui::TextUnformatted(_T("Drop an image here"));
        }
        else
        {
            ImGui::TextUnformatted(_T("No data"));
        }

        pane.hexHovered = ImGui::IsWindowHovered(
            ImGuiHoveredFlags_ChildWindows |
            ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);

        ImGui::EndChild();

        if (focused)
            ImGui::PopStyleColor();
    }

    // Copy only the view (zoom + pan) from one pane to another. The texture
    // size, display size and mouse position are pane-specific and must not be
    // shared, so they are intentionally left untouched.
    static void SyncZoomState(ImGuiImage::State& src, ImGuiImage::State& dst)
    {
        dst.zoomLevel = src.zoomLevel;
        dst.panOffset = src.panOffset;
    }

    // True when the user (or a reset) changed the pane's zoom or pan. The pan
    // offset range only depends on the zoom level, so syncing it across images
    // of different sizes stays in bounds.
    static bool ZoomStateChanged(const ImGuiImage::State& prev,
        const ImGuiImage::State& cur)
    {
        constexpr float eps = 1e-5f;
        return std::fabs(prev.zoomLevel - cur.zoomLevel) > eps ||
            std::fabs(prev.panOffset.x - cur.panOffset.x) > eps ||
            std::fabs(prev.panOffset.y - cur.panOffset.y) > eps;
    }

    // Draw one image pane. `mat` is the image to display (the pane's own RGBA
    // or the difference image), uploaded lazily into `textureId`. Records the
    // pane rect for drop routing and sets the hover flag used for focus.
    static void RenderImagePane(const char* childId, ComparePane& pane,
        GLuint& textureId, const Image::Mat& mat, ImGuiImage::State& zoom,
        const ImVec2& size, bool focused)
    {
        if (focused)
            ImGui::PushStyleColor(ImGuiCol_Border,
                ImVec4(0.30f, 0.60f, 1.00f, 1.00f));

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
        else if (!mat.Empty())
        {
            if (textureId == 0)
                textureId = GLTexture::UploadImage(mat, 0, nullptr, nullptr);

            if (textureId != 0)
            {
                zoom.textureSize = ImVec2((float)mat.Cols(), (float)mat.Rows());
                zoom.maintainAspectRatio = true;
                ImGuiImage::Zoomable(textureId,
                    ImGui::GetContentRegionAvail(), &zoom);
            }
            else
            {
                ImGui::TextUnformatted(_T("No data"));
            }
        }
        else if (pane.path.empty())
        {
            ImGui::TextUnformatted(_T("Drop an image here"));
        }
        else if (pane.nativeFormat)
        {
            if (!pane.imageNotice.empty())
                ImGui::TextWrapped("%s", pane.imageNotice.c_str());
            else
                ImGui::TextWrapped(_T("Set width/height/format to view this "
                    "native format."));
        }
        else
        {
            ImGui::TextUnformatted(_T("No data"));
        }

        pane.hexHovered = ImGui::IsWindowHovered(
            ImGuiHoveredFlags_ChildWindows |
            ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);

        ImGui::EndChild();

        if (focused)
            ImGui::PopStyleColor();
    }

    static void RenderBottomLine(const CompareTab& tab)
    {
        ImGui::Separator();
        if (tab.job != nullptr)
        {
            ImGui::Text("%s   %s",
                _T("PSNR: computing..."), _T("MD5: computing..."));
            return;
        }
        if (!tab.valid)
        {
            ImGui::Text("%s   %s", _T("PSNR: -"), _T("MD5: -"));
            return;
        }

        // Everything is kept on a single line: PSNR/MSE status followed by
        // the raw-byte MD5 of A and B.
        std::string line;
        char psnrBuf[256];
        if (tab.psnrValid)
        {
            std::snprintf(psnrBuf, sizeof(psnrBuf),
                "PSNR: %.2f dB  (MSE %.6g)   A:%dx%d  B:%dx%d",
                tab.psnr, tab.mse, tab.a.width, tab.a.height,
                tab.b.width, tab.b.height);
        }
        else if (tab.a.rgba.Empty() || tab.b.rgba.Empty())
        {
            std::snprintf(psnrBuf, sizeof(psnrBuf), "%s",
                _T("PSNR: N/A (image could not be decoded; hex comparison is still available)"));
        }
        else if (!tab.sizeMatch)
        {
            std::snprintf(psnrBuf, sizeof(psnrBuf),
                _T("PSNR: N/A (dimensions differ: %dx%d vs %dx%d)"),
                tab.a.width, tab.a.height, tab.b.width, tab.b.height);
        }
        else
        {
            std::snprintf(psnrBuf, sizeof(psnrBuf), "%s",
                _T("PSNR: N/A (unsupported pixel depth)"));
        }
        line = psnrBuf;

        line += "   ";
        line += _T("MD5 A:");
        line += ' ';
        if (tab.a.md5.empty())
            line += _T("N/A");
        else
            line += tab.a.md5;

        line += "   ";
        line += _T("MD5 B:");
        line += ' ';
        if (tab.b.md5.empty())
            line += _T("N/A");
        else
            line += tab.b.md5;

        // Difference statistics (only when a same-size difference exists).
        if (tab.diffValid)
        {
            char diffBuf[96];
            std::snprintf(diffBuf, sizeof(diffBuf),
                "   MaxDiff: %d   MeanDiff: %.2f", tab.diffMax, tab.diffMean);
            line += diffBuf;
        }

        ImGui::TextUnformatted(line.c_str());
    }

    static void RenderPathField(CompareContext* cmp, CompareTab& tab,
        ComparePane& pane, int paneIndex, const char* id,
        float width = -FLT_MIN)
    {
        ImGui::SetNextItemWidth(width);
        ImGui::InputTextWithHint(id, _T("no file selected"),
            pane.pathBuf.data(), pane.pathBuf.size(),
            ImGuiInputTextFlags_ReadOnly | ImGuiInputTextFlags_ElideLeft);
        pane.pathFieldActive = ImGui::IsItemActive();
        if (pane.pathFieldActive)
            tab.focusPane = paneIndex;

        if (!pane.path.empty() && ImGui::IsItemHovered() && !ImGui::IsItemActive())
            ImGui::SetTooltip("%s\n%s", pane.path.c_str(),
                _T("Ctrl+C: Copy path / Ctrl+V: Paste path"));

        const char* popupId = (paneIndex == 0) ? "##pathCtxA" : "##pathCtxB";
        if (ImGui::BeginPopupContextItem(popupId))
        {
            ImGui::BeginDisabled(pane.path.empty());
            if (ImGui::MenuItem(_T("Copy path"), "Ctrl+C"))
            {
                ImGui::SetClipboardText(pane.path.c_str());
                CompareNotice(_T("Path copied to clipboard"),
                    ImGuiToastType_Success);
            }
            ImGui::EndDisabled();

            if (ImGui::MenuItem(_T("Paste path"), "Ctrl+V"))
            {
                PasteClipboardPaths(cmp, tab, &pane);
                tab.focusPane = paneIndex;
            }
            ImGui::EndPopup();
        }
    }

    // Fixed width of the native-format settings block (width/height/scope/
    // format + status) when it is pinned to the right edge of a pane's file
    // row. The status slot is fixed so panes A and B always align.
    static constexpr float kNativeStatusWidth = 130.0f;

    static float NativeSettingsWidth()
    {
        const ImGuiStyle& st = ImGui::GetStyle();
        return 70.0f + 70.0f + 80.0f + 140.0f + kNativeStatusWidth
            + st.ItemSpacing.x * 4.0f;
    }

    // Inline width/height/scope/format controls for a native-format pane. This
    // continues on the same row as the path field (SameLine here); the caller
    // reserves horizontal room via -(NativeSettingsWidth() + spacing) so the
    // block is right-aligned. Any edit re-decodes the pane immediately.
    static void RenderNativeSettings(CompareContext* cmp, CompareTab& tab,
        ComparePane& pane, int paneIndex)
    {
        ImGui::PushID(paneIndex);

        // RenderPathField() ends with an InputText, which advances the cursor
        // to the next line; continue on the path row inside the reserved space.
        ImGui::SameLine();

        static std::vector<int> s_nativeFormats;
        if (s_nativeFormats.empty())
        {
            const std::vector<int> all = Format::QueryReadableFormats();
            s_nativeFormats.reserve(all.size());
            for (int f : all)
                if (!Format::IsNormalFormat(f))
                    s_nativeFormats.push_back(f);
        }

        bool changed = false;

        ImGui::SetNextItemWidth(70.0f);
        ImGui::InputInt("##nativeW", &pane.manualWidth, 0);
        if (ImGui::IsItemDeactivatedAfterEdit())
        {
            if (pane.manualWidth < 0) pane.manualWidth = 0;
            changed = true;
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", _T("Width"));
        ImGui::SameLine();

        ImGui::SetNextItemWidth(70.0f);
        ImGui::InputInt("##nativeH", &pane.manualHeight, 0);
        if (ImGui::IsItemDeactivatedAfterEdit())
        {
            if (pane.manualHeight < 0) pane.manualHeight = 0;
            changed = true;
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", _T("Height"));
        ImGui::SameLine();

        RenderFormatScopeCombo("##nativeScope", &pane.formatScope,
            s_nativeFormats, pane.manualFormat, 80.0f);
        ImGui::SameLine();

        const std::vector<int> items = BuildScopeFormatList(s_nativeFormats,
            pane.formatScope, pane.manualFormat);
        const std::string preview = Format::MapFormatToString(pane.manualFormat);
        ImGui::SetNextItemWidth(140.0f);
        if (ImGui::BeginCombo("##nativeFmt", preview.c_str()))
        {
            for (int f : items)
            {
                const bool selected = (f == pane.manualFormat);
                const std::string name = Format::MapFormatToString(f);
                if (ImGui::Selectable(name.c_str(), selected))
                {
                    pane.manualFormat = f;
                    pane.formatScope = FormatScopeForFormat(f);
                    changed = true;
                }
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        // ---- validation status (right-aligned like the settings block) ----
        ImGui::SameLine();
        unsigned int expected = 0;
        const bool valid = ValidateNativeSize(pane.manualWidth, pane.manualHeight,
            pane.manualFormat, pane.fileSize, &expected);

        const char* statusText = _T("OK");
        ImVec4 statusColor(0.40f, 0.85f, 0.40f, 1.0f);
        if (!valid)
        {
            if (pane.manualWidth <= 0 || pane.manualHeight <= 0)
            {
                statusText = _T("set W/H");
                statusColor = ImVec4(0.95f, 0.80f, 0.30f, 1.0f);
            }
            else if (expected == 0)
            {
                statusText = _T("bad size");
                statusColor = ImVec4(0.90f, 0.35f, 0.30f, 1.0f);
            }
            else
            {
                statusText = _T("size mismatch");
                statusColor = ImVec4(0.90f, 0.35f, 0.30f, 1.0f);
            }
        }

        // Pin the status text to the row's right edge so A and B line up
        // regardless of message length.
        const float statusW = ImGui::CalcTextSize(statusText).x;
        const float rightEdgeX = ImGui::GetWindowContentRegionMax().x;
        ImGui::SetCursorPosX(rightEdgeX - statusW);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(statusColor, "%s", statusText);
        if (ImGui::IsItemHovered() && !valid)
        {
            ImGui::SetTooltip(
                _T("Expected %u bytes for %dx%d, file is %lu bytes"),
                expected, pane.manualWidth, pane.manualHeight, pane.fileSize);
        }

        if (changed)
            ApplyNativeSettings(cmp, tab, pane);

        ImGui::PopID();
    }

    // One pane's file row: [Open...] [path field] [native settings]. Both A
    // and B are drawn through this helper so their layout is identical, with
    // the native settings block pinned to the row's right edge.
    static bool RenderPaneRow(CompareContext* cmp, CompareTab& tab,
        ComparePane& pane, int paneIndex, const char* openLabel,
        const char* dialogTitle, const std::string& dialogKey,
        const char* pathId)
    {
        if (ImGui::Button(openLabel))
        {
            tab.focusPane = paneIndex;
            IGFD::FileDialogConfig config;
            config.path = ".";
            config.countSelectionMax = 1;
            ImGuiFileDialog::Instance()->OpenDialog(dialogKey.c_str(),
                dialogTitle, ".*", config);
        }
        ImGui::SameLine();

        const bool showNative =
            (tab.viewMode == CompareTab::VIEW_IMAGE) && pane.nativeFormat;
        if (showNative)
        {
            // Leave exactly the settings block plus one gap on the right; the
            // negative width is relative to the space after the Open button.
            const float spacing = ImGui::GetStyle().ItemSpacing.x;
            RenderPathField(cmp, tab, pane, paneIndex, pathId,
                -(NativeSettingsWidth() + spacing));
        }
        else
        {
            RenderPathField(cmp, tab, pane, paneIndex, pathId);
        }

        if (showNative)
            RenderNativeSettings(cmp, tab, pane, paneIndex);

        return pane.pathFieldActive;
    }

    static void RenderTab(CompareContext* cmp, CompareTab& tab)
    {
        ImGui::PushID((int)tab.id);

        // ---- A / B file picker rows (native settings on the same line) ----
        const bool aFieldActive = RenderPaneRow(cmp, tab, tab.a, 0,
            _T("Open A..."), _T("Open Image A"), tab.dialogKeyA, "##pathA");
        const bool bFieldActive = RenderPaneRow(cmp, tab, tab.b, 1,
            _T("Open B..."), _T("Open Image B"), tab.dialogKeyB, "##pathB");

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
        ImGui::TextUnformatted(_T("View:"));
        ImGui::SameLine();
        if (ImGui::RadioButton(_T("Hex"),
                tab.viewMode == CompareTab::VIEW_HEX))
            tab.viewMode = CompareTab::VIEW_HEX;
        ImGui::SameLine();
        if (ImGui::RadioButton(_T("Image"),
                tab.viewMode == CompareTab::VIEW_IMAGE))
            tab.viewMode = CompareTab::VIEW_IMAGE;

        if (tab.viewMode == CompareTab::VIEW_HEX)
        {
            ImGui::SameLine();
            if (ImGui::Checkbox(_T("Sync scroll"), &tab.syncScroll) &&
                tab.syncScroll)
            {
                if (PaneHasHex(tab.a) && PaneHasHex(tab.b))
                    tab.b.mem.SetScrollY(tab.a.mem.LastScrollY);
            }
            ImGui::SameLine();
            ImGui::Checkbox(_T("Highlight differences"), &tab.highlightDiff);
        }
        else
        {
            ImGui::SameLine();
            ImGui::BeginDisabled(!tab.diffValid);
            ImGui::Checkbox(_T("B: Difference"), &tab.showDiff);
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Checkbox(_T("Sync zoom"), &tab.syncZoom) && tab.syncZoom)
            {
                // Align immediately from the focused pane when the option is
                // turned on, matching how "Sync scroll" behaves.
                if (tab.focusPane == 1)
                    SyncZoomState(tab.b.zoom, tab.a.zoom);
                else
                    SyncZoomState(tab.a.zoom, tab.b.zoom);
            }
            if (!tab.diffValid)
            {
                ImGui::SameLine();
                HelpMarker(_T("The difference image needs two same-size images "
                    "that both decode successfully."));
            }
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(tab.valid ? _T("Results below")
            : _T("Select two images to compare"));

        // ---- panes (reserve the single PSNR/MD5 bottom line) ----
        const float bottomH = ImGui::GetTextLineHeightWithSpacing() +
            ImGui::GetStyle().ItemSpacing.y;
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        float paneH = avail.y - bottomH;
        if (paneH < 50.0f)
            paneH = 50.0f;
        float paneW = (avail.x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        if (paneW < 1.0f)
            paneW = 1.0f;

        if (tab.viewMode == CompareTab::VIEW_IMAGE)
        {
            // Left = reference original (A). Right = B original, or |A-B|.
            const bool showDiff = tab.showDiff && tab.diffValid;
            GLuint& rightTex = showDiff ? tab.diffTextureId : tab.b.textureId;
            const Image::Mat& rightMat = showDiff ? tab.diff : tab.b.rgba;

            const ImGuiImage::State prevA = tab.a.zoom;
            RenderImagePane("##imgA", tab.a, tab.a.textureId, tab.a.rgba,
                tab.a.zoom, ImVec2(paneW, paneH), tab.focusPane == 0);

            // Sync A -> B before B is drawn so an interaction on the left pane
            // is reflected on the right in the same frame.
            if (tab.syncZoom && ZoomStateChanged(prevA, tab.a.zoom))
                SyncZoomState(tab.a.zoom, tab.b.zoom);

            ImGui::SameLine();
            const ImGuiImage::State prevB = tab.b.zoom;
            RenderImagePane("##imgB", tab.b, rightTex, rightMat,
                tab.b.zoom, ImVec2(paneW, paneH), tab.focusPane == 1);

            // Sync B -> A after B is drawn (takes effect next frame).
            if (tab.syncZoom && ZoomStateChanged(prevB, tab.b.zoom))
                SyncZoomState(tab.b.zoom, tab.a.zoom);
        }
        else
        {
            // Left pane A is the reference and never changes; only pane B asks
            // for per-byte background colors, which highlight differing bytes.
            tab.b.mem.BgColorFn = tab.highlightDiff ? &HexDiffBgColor : nullptr;

            RenderHexPane("##hexA", tab.a, ImVec2(paneW, paneH),
                tab.focusPane == 0);
            ImGui::SameLine();
            RenderHexPane("##hexB", tab.b, ImVec2(paneW, paneH),
                tab.focusPane == 1);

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
        }

        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            if (tab.a.hexHovered)
                tab.focusPane = 0;
            else if (tab.b.hexHovered)
                tab.focusPane = 1;
        }

        // ---- bottom PSNR line ----
        RenderBottomLine(tab);

        HandlePathShortcuts(cmp, tab, aFieldActive, bFieldActive);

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

        // Free this tab's GL textures before the tab object is erased.
        GLTexture::Delete(tab->a.textureId);
        GLTexture::Delete(tab->b.textureId);
        GLTexture::Delete(tab->diffTextureId);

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

        // Free all GL textures (must run with the GL context current, which is
        // the case here -- CloseCompareWindow runs on the render thread).
        for (std::unique_ptr<CompareTab>& tab : cmp->tabs)
        {
            GLTexture::Delete(tab->a.textureId);
            GLTexture::Delete(tab->b.textureId);
            GLTexture::Delete(tab->diffTextureId);
        }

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
        const std::vector<std::string>& filePaths, float dropX, float dropY)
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

        // Two or more files - A then B.
        if (files.size() >= 2)
        {
            SetPaneFile(cmp, *tab, tab->a, files[0]);
            SetPaneFile(cmp, *tab, tab->b, files[1]);
            tab->focusPane = 1;
            return true;
        }

        // One file - the pane under the drop point. When the drop misses both
        // hex areas, split at the midpoint between the rendered panes.
        ComparePane* target = PaneUnderPoint(*tab, dropX, dropY);
        if (target == nullptr)
        {
            float midX = 0.0f;
            if (tab->a.rectValid && tab->b.rectValid)
            {
                midX = (tab->a.rectMax.x + tab->b.rectMin.x) * 0.5f;
            }
            else
            {
                midX = ImGui::GetMainViewport()->Pos.x +
                    ImGui::GetMainViewport()->Size.x * 0.5f;
            }
            target = (dropX >= midX) ? &tab->b : &tab->a;
        }

        tab->focusPane = (target == &tab->b) ? 1 : 0;
        SetPaneFile(cmp, *tab, *target, files[0]);
        return true;
    }
} // namespace Application
