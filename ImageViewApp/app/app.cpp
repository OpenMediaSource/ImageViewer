#include "app_common.h"
#include "app_config.h"
#include "app_dialogs.h"
#include "app_fs.h"
#include "app_ui_common.h"
#include "image_settings.h"
#include "image_window.h"
#include "plugin_perf.h"
#include "viewer_session.h"

namespace Application
{
    static AppContext& appContext = GetAppContext();

    void Initialize()
    {
        // Initialize translation system (detect system language)
        i18n::Init();

        // Discover and start the out-of-process image plugin (optional).
        Plugins::GetImagePluginClient().Initialize();

        // Perf monitoring: honor PERF_STAT / PERF_TRACE env vars, then sync
        // menu toggles with the resulting state.
        ImageUtils::PerfInitFromEnv();
        appContext.perfStats = ImageUtils::PerfIsEnabled() != 0;
        appContext.perfTraceRec = ImageUtils::PerfTraceIsActive() != 0;

        ImGuiIO* io = &ImGui::GetIO();
        // Persist the window layout with the other user settings instead of the
        // default CWD-relative "imgui.ini" (which is unwritable when launched
        // from Finder, where CWD is "/").
        static const std::string iniPath = Platform::ConfigPath("imgui.ini");
        io->IniFilename = iniPath.c_str();
        // We must load a font before loading notify, because we cannot merge font-awesome with default font
        // FontDataOwnedByAtlas = false is required (also in ImGui::MergeIconsWithLatestFont())
        // because otherwise ImGui will call free() while freeing resources which will lead into a crash
        // since tahoma is defined as readonly and wasn't allocated with malloc()
        ImFontConfig font_cfg;
        font_cfg.FontDataOwnedByAtlas = false;
        io->Fonts->AddFontFromMemoryTTF((void*)tahoma, sizeof(tahoma), DEFAULT_FONT_SIZE, &font_cfg);

        // Merge CJK font for Chinese UI (try system fonts first)
        {
            ImFontConfig cjkCfg;
            cjkCfg.MergeMode = true;
            cjkCfg.FontDataOwnedByAtlas = false;
            // Build glyph ranges for CJK (Simplified Chinese)
            static const ImWchar cjkRanges[] = {
                0x0020, 0x00FF,   // Basic Latin + Latin Supplement
                0x2000, 0x206F,   // General Punctuation
                0x3000, 0x30FF,   // CJK Symbols and Punctuation, Hiragana, Katakana
                0x4E00, 0x9FFF,   // CJK Unified Ideographs (common)
                0xFF00, 0xFFEF,   // Halfwidth and Fullwidth Forms
                0,
            };
            bool cjkLoaded = false;
            const char* cjkFontPaths[] = {
#ifdef _WIN32
                "C:\\Windows\\Fonts\\msyh.ttc",
                "C:\\Windows\\Fonts\\simhei.ttf",
                "C:\\Windows\\Fonts\\simsun.ttc",
#elif defined(__APPLE__)
                // PingFang ships on every modern macOS; the others are fallbacks.
                "/System/Library/Fonts/PingFang.ttc",
                "/System/Library/Fonts/Hiragino Sans GB.ttc",
                "/Library/Fonts/Arial Unicode.ttf",
#else
                "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
                "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
                "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
#endif
                nullptr
            };
            for (int i = 0; cjkFontPaths[i] && !cjkLoaded; ++i) {
                FILE* f = fopen(cjkFontPaths[i], "rb");
                if (f) { fclose(f); cjkLoaded = true; }
                if (cjkLoaded)
                    io->Fonts->AddFontFromFileTTF(cjkFontPaths[i], DEFAULT_FONT_SIZE, &cjkCfg, cjkRanges);
            }
            if (!cjkLoaded) {
                LOGW("CJK font not found; Chinese text may display as boxes");
            }
        }

        // Initialize notify
        ImGui::MergeIconsWithLatestFont(16.f, false);
        appContext.showFontSize = DEFAULT_FONT_SIZE;
        LoadConfig(&appContext);
        ApplyTheme(appContext.theme);

        appContext.imageBits.reset();
        memset(appContext.imageContext, 0, sizeof(appContext.imageContext));
        appContext.supportedFormats.reserve(256);
        appContext.supportedFormats = Format::QueryReadableFormats();
        appContext.writableFormats = Format::QueryWritableFormats();
        // NOTE: debug batch open (openFiles.txt) is deferred to the first
        // rendered frame 鈥?see RenderUi(). Opening here would size windows
        // from a not-yet-initialized (0,0) main viewport.
        SetLogOutputMode(LOG_OUTPUT_NONE);
    }

    AppStatus RenderUi()
    {
#ifndef NDEBUG
        // openFiles.txt batch open must run inside a frame: OpenImageFile
        // derives window geometry from the main viewport, which is (0,0)
        // before the first ImGui::NewFrame() and would yield zero-sized
        // windows that never expand.
        static bool sOpenedFileList = false;
        if (!sOpenedFileList) { sOpenedFileList = true; LoadFilesFromFileList(); }
#endif
        // Finalize any completed async image loads before rendering
        for (const auto& failure : PollAsyncLoads(&appContext))
        {
            char errBuf[512];
            snprintf(errBuf, sizeof(errBuf), _T("Load failed: %s"),
                failure.errorMessage.c_str());
            AppNoticeMessage(_T("Load Failed"), errBuf,
                ImGuiToastType_Error, 500);
        }

        RenderWindowMenuBar(&appContext);

        if (appContext.showAbout) { RenderAboutWindow(&appContext.showAbout); }
        if (appContext.showPerf) { RenderPerfWindow(&appContext.showPerf); }
        if (appContext.showAppColorPicker) { RenderColorPicker(&appContext.showAppColorPicker); }

        if (appContext.currentMode == MODE_BATCH_FMTTRANS)
        {
            // ---- Batch Convert Mode ----
            if (!appContext.batchContext)
                appContext.batchContext = CreateBatchContext(
                    appContext.supportedFormats, appContext.writableFormats);
            RenderBatchConvertWindow(appContext.batchContext);
        }
        else if (appContext.currentMode == MODE_BATCH_SCALE)
        {
            // ---- Batch Scale Mode ----
            if (!appContext.batchScaleContext)
                appContext.batchScaleContext = CreateBatchScaleContext(
                    appContext.supportedFormats);
            RenderBatchScaleWindow(appContext.batchScaleContext);
        }
        else if (appContext.currentMode == MODE_BATCH_POST)
        {
            // ---- Batch Post-process Mode (plugin POSTPROCESS op) ----
            if (!appContext.batchPostContext)
                appContext.batchPostContext = CreateBatchPostContext(
                    appContext.supportedFormats);
            RenderBatchPostWindow(appContext.batchPostContext);
        }
        else if (appContext.currentMode == MODE_BATCH_RENAME)
        {
            // ---- Batch Rename Mode ----
            if (!appContext.batchRenameContext)
            {
                const std::string lastDir =
                    GetDirectoryFromFilePath(appContext.openPath);
                appContext.batchRenameContext = CreateBatchRenameContext(
                    appContext.supportedFormats,
                    IsDirectoryPath(lastDir) ? lastDir : std::string());
            }
            RenderBatchRenameWindow(appContext.batchRenameContext,
                &appContext);
        }
        else if (appContext.currentMode == MODE_SUPER_RES)
        {
            if (!appContext.superResContext)
                appContext.superResContext = CreateSuperResContext(
                    appContext.supportedFormats, appContext.writableFormats);
            RenderSuperResWindow(appContext.superResContext);
        }
        else if (appContext.currentMode == MODE_RESTORE)
        {
            if (!appContext.restoreContext)
                appContext.restoreContext = CreateRestoreContext(
                    appContext.supportedFormats, appContext.writableFormats);
            RenderRestoreWindow(appContext.restoreContext);
        }
        else if (appContext.currentMode == MODE_BATCH_WATERMARK)
        {
            // ---- Batch Watermark Mode (plugin or CPU fallback) ----
            if (!appContext.batchWatermarkContext)
            {
                const std::string lastDir =
                    GetDirectoryFromFilePath(appContext.openPath);
                appContext.batchWatermarkContext =
                    CreateBatchWatermarkContext(appContext.supportedFormats,
                        appContext.writableFormats,
                        IsDirectoryPath(lastDir) ? lastDir : std::string());
            }
            RenderBatchWatermarkWindow(appContext.batchWatermarkContext);
        }
        else if (appContext.currentMode == MODE_SDR2HDR)
        {
            if (!appContext.sdr2hdrContext)
                appContext.sdr2hdrContext = CreateSdr2HdrContext(
                    appContext.supportedFormats, appContext.writableFormats);
            RenderSdr2HdrWindow(appContext.sdr2hdrContext);
        }
        else if (appContext.currentMode == MODE_HDR2SDR)
        {
            if (!appContext.hdr2sdrContext)
                appContext.hdr2sdrContext = CreateHdr2SdrContext(
                    appContext.supportedFormats, appContext.writableFormats);
            RenderHdr2SdrWindow(appContext.hdr2sdrContext);
        }
        else if(appContext.currentMode == MODE_COMPARE)
        {
            OpenCompareWindow(&appContext);
            RenderCompareWindow(&appContext);
        }
        else
        {
            // ---- Viewer Mode (existing behavior) ----
            for (std::size_t i = 0; i < appContext.imageBits.size(); ++i) {
                if (appContext.imageBits.test(i)) {
                    ImageContext* imgCtx = appContext.imageContext[i];
                    if (imgCtx->imgWindowOpen)
                    {
                        imgCtx->supportedFormats = appContext.supportedFormats;
                        RenderImageWindow(imgCtx);
                    }
                    else {
                        // Async load still in progress 鈥?wait for completion
                        if (imgCtx->isLoading) {
                            AsyncThreadReap(imgCtx->loadThread);
                            imgCtx->isLoading = false;
                        }
                        DestroyFmtTrans(imgCtx);
                        imgCtx->frameCache.clear();
                        GLTexture::Delete(imgCtx->textureId);
                        GLTexture::Delete(imgCtx->demoTextureId);
                        appContext.imageContext[i] = NULL;
                        appContext.imageBits.set(i, false);
                        RemoveManualSettingsPrompt(imgCtx);
                        delete imgCtx;
                    }
                }
            }
        }

        // Toasts must be rendered every frame so their lifetime can expire.
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 5.f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(43.f / 255.f, 43.f / 255.f, 43.f / 255.f, 100.f / 255.f));
        ImGui::RenderNotifications();
        ImGui::PopStyleVar(1);
        ImGui::PopStyleColor(1);

        return appContext.appStatus;
    }

    void CleanUp()
    {
        // Persist settings (theme + recent files) to appConfig.txt,
        // then drop the legacy recentFiles.txt if it still exists.
        SaveConfig(&appContext);

        // Stop the compare worker first 鈥?it holds its own Mat snapshots
        // (shared pixel data), so joining before the image windows are
        // reaped below is safe either way. Also frees its GL textures.
        CloseCompareWindow(&appContext);

        // Wait for any pending async image loads before destroying contexts
        for (std::size_t i = 0; i < appContext.imageBits.size(); ++i) {
            if (appContext.imageBits.test(i)) {
                ImageContext* imgCtx = appContext.imageContext[i];
                if (imgCtx && imgCtx->isLoading) {
                    AsyncThreadReap(imgCtx->loadThread);
                    imgCtx->isLoading = false;
                }
            }
        }

        for (std::size_t i = 0; i < appContext.imageBits.size(); ++i) {
            if (appContext.imageBits.test(i)) {
                ImageContext* imgCtx = appContext.imageContext[i];
                // Join the conversion worker before the context is freed.
                DestroyFmtTrans(imgCtx);
                imgCtx->frameCache.clear();
                GLTexture::Delete(imgCtx->textureId);
                GLTexture::Delete(imgCtx->demoTextureId);
                appContext.imageContext[i] = NULL;
                appContext.imageBits.set(i, false);
                RemoveManualSettingsPrompt(imgCtx);
                delete imgCtx;
            }
        }
        DestroyBatchContext(appContext.batchContext);
        DestroyBatchScaleContext(appContext.batchScaleContext);
        DestroyBatchPostContext(appContext.batchPostContext);
        DestroyBatchRenameContext(appContext.batchRenameContext);
        DestroyBatchWatermarkContext(appContext.batchWatermarkContext);
        DestroySuperResContext(appContext.superResContext);
        DestroyRestoreContext(appContext.restoreContext);
        DestroySdr2HdrContext(appContext.sdr2hdrContext);
        DestroyHdr2SdrContext(appContext.hdr2sdrContext);
        // Join the perf poller before the client tears the sandboxes down: it
        // may be blocked inside a query.
        StopPluginPerfPanel();
        Plugins::GetImagePluginClient().Shutdown();
    }
}
