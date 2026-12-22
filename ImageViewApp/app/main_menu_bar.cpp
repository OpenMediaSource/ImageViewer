#include "app_common.h"
#include "app_config.h"
#include "app_fs.h"
#include "app_ui_common.h"
#include "plugin_menu.h"
#include "viewer_session.h"

namespace Application
{
    // ---- Mode helpers ----
    static bool TrySetMode(AppContext* appCtx, AppMode mode)
    {
        appCtx->currentMode = mode;
        return true;
    }

    void RenderWindowMenuBar(AppContext* appCtx)
    {
        if (ImGui::BeginMainMenuBar())
        {
            if (ImGui::BeginMenu(_T("File")))
            {
                IMGUI_APP_MARKER("Menu/File");
                //RenderWindowMenuBarFileOption(appCtx);
                if (ImGui::MenuItem(_T("Open"), _T("Ctrl+O")))
                {
                    IGFD::FileDialogConfig config;
                    const std::string lastDir = GetDirectoryFromFilePath(appCtx->openPath);
                    config.path = IsDirectoryPath(lastDir) ? lastDir : ".";
                    config.countSelectionMax = 0;
                    ImGuiFileDialog::Instance()->OpenDialog("ChooseFileDlgKey", _T("Choose Files"), ".*", config);
                }
                if (ImGui::MenuItem(_T("Save"), _T("Ctrl+S"))) {}
                if (ImGui::MenuItem(_T("Save As.."))) {}
                if (ImGui::BeginMenu(_T("Recent Files")))
                {
                    // --- Recent files list ---
                    if (!appCtx->recentFiles.empty())
                    {
                        for (size_t i = 0; i < appCtx->recentFiles.size(); i++)
                        {
                            std::string fileName = ImageUtils::GetFileName(appCtx->recentFiles[i]);
                            std::string label = std::to_string(i + 1) + ". " + fileName;
                            // Check if file still exists on disk
                            bool exists = FileExists(appCtx->recentFiles[i]);
                            if (ImGui::MenuItem(label.c_str(), nullptr, false, exists))
                            {
                                OpenImageFile(appCtx, appCtx->recentFiles[i]);
                            }
                            if (ImGui::BeginItemTooltip())
                            {
                                ImGui::TextUnformatted(appCtx->recentFiles[i].c_str());
                                ImGui::EndTooltip();
                            }
                        }
                    }
                    ImGui::Separator();
                    if (ImGui::MenuItem(_T("Clear Recent Files")))
                    {
                        appCtx->recentFiles.clear();
                    }
                    ImGui::EndMenu();
                }
                ImGui::Separator();
                if (ImGui::MenuItem(_T("Quit"), _T("Alt+F4"))) {
                    appCtx->appStatus = AppStatus::STATUS_QUIT;
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Settings")))
            {
                IMGUI_APP_MARKER("Menu/Settings");
                if (ImGui::BeginMenu(_T("Background")))
                {
                    IMGUI_APP_MARKER("Memu/Background");
                    bool isDark = (appCtx->theme == THEME_DARK);
                    bool isLight = (appCtx->theme == THEME_LIGHT);
                    bool isClassic = (appCtx->theme == THEME_CLASSIC);
                    if (ImGui::MenuItem(_T("Dark"), nullptr, &isDark))
                    {
                        appCtx->theme = THEME_DARK;
                        ApplyTheme(THEME_DARK);
                    }
                    if (ImGui::MenuItem(_T("Light"), nullptr, &isLight))
                    {
                        appCtx->theme = THEME_LIGHT;
                        ApplyTheme(THEME_LIGHT);
                    }
                    if (ImGui::MenuItem(_T("Classic"), nullptr, &isClassic))
                    {
                        appCtx->theme = THEME_CLASSIC;
                        ApplyTheme(THEME_CLASSIC);
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu(_T("FontSize")))
                {
                    IMGUI_APP_MARKER("Memu/FontSize");
#define MAX_FONT_SIZE_CNT 12
                    int sz[MAX_FONT_SIZE_CNT] = { 10,11,12,13,14,15,16,17,18,19,20,21 };
                    float oldFontSize = appCtx->showFontSize;
                    for (int i = 0; i < MAX_FONT_SIZE_CNT; i++)
                    {
                        bool isSelected = (int(appCtx->showFontSize) == sz[i]);
                        char buffer[64];
                        sprintf(buffer, "%d", sz[i]);
                        ImGui::MenuItem(buffer, "", &isSelected);
                        if (isSelected)
                            appCtx->showFontSize = 1.0 * sz[i];
                    }
                    float fontScale = appCtx->showFontSize / oldFontSize;
                    if (fontScale != 1.0f)
                    {
                        float factor = appCtx->showFontSize / DEFAULT_FONT_SIZE;
                        ImGuiIO& io = ImGui::GetIO();
                        io.FontGlobalScale = factor;
                        ImGuiStyle& style = ImGui::GetStyle();
                        style.ScaleAllSizes(factor);
                        LOGI("font size %.1f, show font size %.1f\n",
                            ImGui::GetFontSize(), appCtx->showFontSize);
                    }

                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu(_T("Language")))
                {
                    bool isEn = (i18n::GetLanguage() == i18n::LANG_EN);
                    bool isZh = (i18n::GetLanguage() == i18n::LANG_ZH_CN);
                    if (ImGui::MenuItem(_T("English"), "", &isEn))   i18n::SetLanguage(i18n::LANG_EN);
                    if (ImGui::MenuItem(_T("Chinese"), "", &isZh))      i18n::SetLanguage(i18n::LANG_ZH_CN);
                    ImGui::EndMenu();
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("View")))
            {
                IMGUI_APP_MARKER("Menu/View");
                ImGui::MenuItem(_T("Perf Stats Window"), "", &appCtx->showPerf);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Mode")))
            {
                IMGUI_APP_MARKER("Menu/Mode");
                bool isViewer = (appCtx->currentMode == MODE_VIEWER);
                bool isCompare = (appCtx->currentMode == MODE_COMPARE);
                if (ImGui::MenuItem(_T("Viewer Mode"), "", &isViewer))
                    TrySetMode(appCtx, MODE_VIEWER);
                if (ImGui::MenuItem(_T("Compare Mode"), "", &isCompare))
                    TrySetMode(appCtx, MODE_COMPARE);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Batch")))
            {
                IMGUI_APP_MARKER("Menu/Batch");
                // Batch processing runs on the CPU except the watermark, which
                // is an imagegl plugin op and is gated on that capability.
                bool isFmt = (appCtx->currentMode == MODE_BATCH_FMTTRANS);
                bool isScale = (appCtx->currentMode == MODE_BATCH_SCALE);
                bool isPost = (appCtx->currentMode == MODE_BATCH_POST);
                bool isRename = (appCtx->currentMode == MODE_BATCH_RENAME);
                bool isWatermark =
                    (appCtx->currentMode == MODE_BATCH_WATERMARK);
                if (ImGui::MenuItem(_T("Batch Format Trans"), "", &isFmt))
                    TrySetMode(appCtx, MODE_BATCH_FMTTRANS);
                if (ImGui::MenuItem(_T("Batch Scale"), "", &isScale))
                    TrySetMode(appCtx, MODE_BATCH_SCALE);
                // Post-process has no CPU path: without the plugin op the batch
                // could only fail per file, so the entry stays disabled.
                const bool postReady =
                    Plugins::GetImagePluginClient().Available() &&
                    Plugins::GetImagePluginClient().HasOp(IVP_OP_POSTPROCESS);
                if (ImGui::MenuItem(_T("Batch Post-process"), "",
                        &isPost, postReady))
                    TrySetMode(appCtx, MODE_BATCH_POST);
                if (ImGui::MenuItem(_T("Batch Rename"), "", &isRename))
                    TrySetMode(appCtx, MODE_BATCH_RENAME);
                if (ImGui::MenuItem(_T("Batch Watermark"), "",
                        &isWatermark))
                    TrySetMode(appCtx, MODE_BATCH_WATERMARK);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Image Accelerate")))
            {
                IMGUI_APP_MARKER("Menu/Image Accelerate");
                Plugins::ImagePluginClient& plugin =
                    Plugins::GetImagePluginClient();
                const bool pluginReady = plugin.Available();
                const bool scaleReady =
                    pluginReady && plugin.HasOp(IVP_OP_SCALE);
                const bool restoreReady =
                    pluginReady && plugin.HasOp(IVP_OP_RESTORE);
                const bool sdr2hdrReady =
                    pluginReady && plugin.HasOp(IVP_OP_SDR2HDR);
                const bool hdr2sdrReady =
                    pluginReady && plugin.HasOp(IVP_OP_HDR2SDR);
                // A greyed menu with no explanation reads as a broken feature.
                // The client keeps the discovery/spawn failure reason, so show
                // it together with the path it looked in, and offer a reload so
                // dropping the DLL in while the app runs does not force a
                // restart. Reload stays hidden while the plugin is alive: a
                // running job may still hold the current sandbox.
                if (!pluginReady)
                {
                    const std::string& why = plugin.LastError();
                    ImGui::TextDisabled("%s", why.empty()
                        ? _T("Image plugin unavailable") : why.c_str());
                    ImGui::TextDisabled("%s",
                        _T("Configure plugins/plugins.conf or put imagegl_plugin.dll in plugins/imagegl next to the app"));
                    if (ImGui::MenuItem(_T("Reload image plugins")))
                        plugin.ReloadPlugin();
                    ImGui::Separator();
                }
                bool isSuperRes = (appCtx->currentMode == MODE_SUPER_RES);
                if (ImGui::MenuItem(_T("Upscale to 4K"), "", &isSuperRes,
                    scaleReady))
                    TrySetMode(appCtx, MODE_SUPER_RES);
                bool isRestore = (appCtx->currentMode == MODE_RESTORE);
                if (ImGui::MenuItem(_T("Restore"), "", &isRestore,
                    restoreReady))
                    TrySetMode(appCtx, MODE_RESTORE);
                bool isSdr2Hdr = (appCtx->currentMode == MODE_SDR2HDR);
                if (ImGui::MenuItem(_T("SDR to HDR"), "", &isSdr2Hdr,
                    sdr2hdrReady))
                    TrySetMode(appCtx, MODE_SDR2HDR);
                bool isHdr2Sdr = (appCtx->currentMode == MODE_HDR2SDR);
                if (ImGui::MenuItem(_T("HDR to SDR"), "", &isHdr2Sdr,
                    hdr2sdrReady))
                    TrySetMode(appCtx, MODE_HDR2SDR);
                ImGui::EndMenu();
            }
            RenderPluginMenu();
            if (ImGui::BeginMenu(_T("Debug")))
            {
                IMGUI_APP_MARKER("Menu/Debug");
                ImGui::MenuItem(_T("Show FPS"), "", &appCtx->showFps);
#ifndef NDEBUG
                if (ImGui::MenuItem(_T("Log to File"), "", &appCtx->enableLogToFile)) {
                    SetLogOutputMode(appCtx->enableLogToFile ? LOG_OUTPUT_FILE : LOG_OUTPUT_NONE);
                }
#endif
                //ImGui::MenuItem(_T("ColorPicker"), "", &appCtx->showAppColorPicker);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Help")))
            {
                IMGUI_APP_MARKER("Help");
                ImGui::MenuItem(_T("About ImageViewer"), NULL, &appCtx->showAbout);
                ImGui::EndMenu();
            }

            // Right-aligned status text: FPS + compact perf summary
            {
                char rightText[256] = {};
                if (appCtx->showFps)
                {
                    ImGuiIO& io = ImGui::GetIO();
                    snprintf(rightText, sizeof(rightText), "FPS: %.1f (%.3f ms)",
                             io.Framerate, 1000.0f / io.Framerate);
                }
                if (appCtx->perfStats)
                {
                    ImageUtils::PerfStatItem items[64];
                    int n = ImageUtils::PerfGetStats(items, 64);
                    char perfPart[128] = {};
                    for (int i = 0; i < n; ++i)
                    {
                        if (strcmp(items[i].name, "convert.total") == 0 ||
                            strcmp(items[i].name, "scale.total") == 0)
                        {
                            snprintf(perfPart, sizeof(perfPart), " | %s %.2f ms",
                                     items[i].name, items[i].stat.lastMs);
                            break;
                        }
                    }
                    if (perfPart[0] == 0)
                        snprintf(perfPart, sizeof(perfPart), " | perf ON (%d slots)", n);
                    size_t len = strlen(rightText);
                    snprintf(rightText + len, sizeof(rightText) - len, "%s", perfPart);
                }
                if (rightText[0])
                {
                    float textWidth = ImGui::CalcTextSize(rightText).x;
                    ImGui::SameLine(ImGui::GetWindowWidth() - textWidth - ImGui::GetStyle().ItemSpacing.x);
                    ImGui::TextUnformatted(rightText);
                }
            }

            ImGui::EndMainMenuBar();
        }
        // display
        if (ImGuiFileDialog::Instance()->IsOpened("ChooseFileDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("ChooseFileDlgKey",
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize())) {
            if (ImGuiFileDialog::Instance()->IsOk()) {
                auto selection = ImGuiFileDialog::Instance()->GetSelection();
                std::vector<std::string> paths;
                paths.reserve(selection.size());
                for (const auto& item : selection)
                    paths.push_back(item.second);
                OpenImageFiles(paths);
            }
            ImGuiFileDialog::Instance()->Close();
        }
    }
}
