// Anime4K Restore mode — ImGui panel only.
//
// The worker lives in restore_job.cpp (ImageGL::GlRestore); this file never
// touches the image pipeline directly.

#include "restore.h"

#include "imgui.h"

#include "app.h"
#include "file_dialog_utils.h"
#include "i18n.h"

#include "glrestore.h"
#include "imageformat.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"

#include <cstdio>

namespace Application
{
    namespace
    {
        // ASCII model labels on purpose (same policy as
        // FormatCapabilitySuffix), so no i18n entries are needed.
        struct RestorePresetItem
        {
            const char* label;
            ImageGL::GlRestoreMode mode;
        };

        const RestorePresetItem kRestorePresets[] = {
            { "Restore CNN VL (quality)", ImageGL::GL_RESTORE_CNN_VL },
            { "Restore CNN L",            ImageGL::GL_RESTORE_CNN_L },
            { "Restore CNN M (fast)",     ImageGL::GL_RESTORE_CNN_M },
            { "Restore CNN Soft VL",      ImageGL::GL_RESTORE_CNN_SOFT_VL },
            { "Restore CNN Soft M",       ImageGL::GL_RESTORE_CNN_SOFT_M },
            { "Restore GAN UL",           ImageGL::GL_RESTORE_GAN_UL },
        };
        const int kRestorePresetCount =
            static_cast<int>(sizeof(kRestorePresets)
                / sizeof(kRestorePresets[0]));

        // Plain name array for ImGui::Combo (keeps the same order).
        const char* const kRestorePresetNames[kRestorePresetCount] = {
            kRestorePresets[0].label, kRestorePresets[1].label,
            kRestorePresets[2].label, kRestorePresets[3].label,
            kRestorePresets[4].label, kRestorePresets[5].label,
        };
    }

    void RestoreContext::ProbeSourceInfo()
    {
        haveSourceInfo = false;
        srcW = 0;
        srcH = 0;
        srcFormat = 0;
        sourceError.clear();

        if (job.settings.inputPath.empty())
        {
            sourceError = _T("Select an image file");
            return;
        }

        int width = 0, height = 0, channels = 0, format = 0;
        unsigned long size = 0;
        if (Image::ImProbe(job.settings.inputPath, width, height,
            channels, format, size) != 0)
        {
            sourceError = _T("Unsupported source format");
            return;
        }
        if (width <= 0 || height <= 0)
        {
            sourceError = _T("Unsupported source format");
            return;
        }

        haveSourceInfo = true;
        srcW = width;
        srcH = height;
        srcFormat = format;
    }

    int RestoreContext::OutputFormat() const
    {
        if (curFormatIdx > 0 &&
            curFormatIdx <= static_cast<int>(writableFormats.size()))
        {
            return writableFormats[curFormatIdx - 1];
        }
        return 0; // same as source
    }

    RestoreContext* CreateRestoreContext(
        const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats)
    {
        RestoreContext* ctx = new RestoreContext();
        ctx->supportedFormats = supportedFormats;
        ctx->writableFormats = writableFormats;
        return ctx;
    }

    void DestroyRestoreContext(RestoreContext*& ctx)
    {
        if (!ctx)
            return;
        ctx->job.Cancel();
        ctx->job.Join();
        // Restore the global Anime4K configuration so other GPU paths keep
        // their default (disabled) state.
        ImageGL::GlRestoreResetConfig();
        delete ctx;
        ctx = nullptr;
    }

    void RenderRestoreWindow(RestoreContext* ctx)
    {
        if (!ctx)
            return;
        RestoreJob& job = ctx->job;

        const bool running = job.IsRunning();
        const ImVec2 viewportSize = ImGui::GetMainViewport()->Size;
        const float menuBarHeight = ImGui::GetFrameHeight();
        ImGui::SetNextWindowPos(ImVec2(0, menuBarHeight), ImGuiCond_Always);
        ImGui::SetNextWindowSize(
            ImVec2(viewportSize.x, viewportSize.y - menuBarHeight),
            ImGuiCond_Always);
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar
            | ImGuiWindowFlags_NoResize
            | ImGuiWindowFlags_NoMove
            | ImGuiWindowFlags_NoCollapse
            | ImGuiWindowFlags_NoSavedSettings;
        char windowLabel[128];
        snprintf(windowLabel, sizeof(windowLabel), "%s##animeRestore",
            _T("Restore"));
        if (!ImGui::Begin(windowLabel, nullptr, flags))
        {
            ImGui::End();
            return;
        }

        const bool restoreAvailable = ImageGL::GlRestoreIsAvailable();

        // ---- Input image ----
        ImGui::SeparatorText(_T("Input"));
        ImGui::TextUnformatted(_T("Input Image"));
        ImGui::SameLine();
        char inputBuf[512] = {};
        strncpy(inputBuf, job.settings.inputPath.c_str(),
            sizeof(inputBuf) - 1);
        ImGui::PushItemWidth(430);
        if (ImGui::InputText("##animeRestoreInputPath", inputBuf,
            sizeof(inputBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            job.settings.inputPath = inputBuf;
            ctx->ProbeSourceInfo();
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##animeRestoreInput")))
        {
            IGFD::FileDialogConfig config;
            std::string lastSlash = job.settings.inputPath;
            const size_t slash = lastSlash.find_last_of("/\\");
            config.path = (slash == std::string::npos)
                ? "." : lastSlash.substr(0, slash);
            config.countSelectionMax = 1;
            ImGuiFileDialog::Instance()->OpenDialog(
                "AnimeRestoreImageDlgKey", _T("Choose File"), ".*", config);
        }
        if (ImGuiFileDialog::Instance()->IsOpened("AnimeRestoreImageDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("AnimeRestoreImageDlgKey",
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                job.settings.inputPath =
                    ImGuiFileDialog::Instance()->GetFilePathName();
                ctx->ProbeSourceInfo();
            }
            ImGuiFileDialog::Instance()->Close();
        }

        // ---- Source info ----
        ImGui::SeparatorText(_T("Source"));
        if (ctx->haveSourceInfo)
        {
            // Restore keeps the source dimensions — show it explicitly so the
            // mode is not confused with upscaling.
            ImGui::Text(_T("Source: %d x %d (%s)"), ctx->srcW, ctx->srcH,
                Format::MapFormatToString(ctx->srcFormat).c_str());
            ImGui::SameLine();
            ImGui::Text(_T("Output Size: %d x %d"), ctx->srcW, ctx->srcH);
        }
        else
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                ctx->sourceError.c_str());
        }

        // ---- Restore settings ----
        ImGui::SeparatorText(_T("Restore Settings"));
        ImGui::TextUnformatted(_T("Preset"));
        ImGui::SameLine();
        if (ctx->presetIdx < 0 || ctx->presetIdx >= kRestorePresetCount)
            ctx->presetIdx = 0;
        ImGui::PushItemWidth(220);
        ImGui::Combo("##animeRestorePreset", &ctx->presetIdx,
            kRestorePresetNames, kRestorePresetCount);
        ImGui::PopItemWidth();

        ImGui::TextUnformatted(_T("Texture Budget (MB)"));
        ImGui::SameLine();
        ImGui::InputInt("##animeRestoreMaxTextureMb",
            &job.settings.maxTextureMb);
        if (job.settings.maxTextureMb < 0)
            job.settings.maxTextureMb = 0;

        if (!restoreAvailable)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                _T("Anime4K is not available"));
        }

        // ---- Output settings ----
        ImGui::SeparatorText(_T("Dst Settings"));
        ImGui::TextUnformatted(_T("Output Directory"));
        ImGui::SameLine();
        char outputDirBuf[512] = {};
        strncpy(outputDirBuf, job.settings.outputDir.c_str(),
            sizeof(outputDirBuf) - 1);
        ImGui::PushItemWidth(430);
        if (ImGui::InputText("##animeRestoreOutputDir", outputDirBuf,
            sizeof(outputDirBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            job.settings.outputDir = outputDirBuf;
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##animeRestoreOutput")))
        {
            IGFD::FileDialogConfig config;
            config.path = job.settings.outputDir.empty()
                ? "." : job.settings.outputDir;
            ImGuiFileDialog::Instance()->OpenDialog(
                "AnimeRestoreOutputDirDlgKey",
                _T("Choose Directory"), nullptr, config);
        }
        if (ImGuiFileDialog::Instance()->IsOpened(
                "AnimeRestoreOutputDirDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display(
                "AnimeRestoreOutputDirDlgKey", ImGuiWindowFlags_NoCollapse,
                Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                job.settings.outputDir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
            }
            ImGuiFileDialog::Instance()->Close();
        }

        ImGui::TextUnformatted(_T("Output Format"));
        ImGui::SameLine();
        if (ctx->curFormatIdx >= 1 +
            static_cast<int>(ctx->writableFormats.size()))
            ctx->curFormatIdx = ctx->kSameFormatIdx;
        const int currentFormat = ctx->OutputFormat();
        RenderFormatScopeCombo("##animeRestoreScope", &ctx->formatScope,
            ctx->writableFormats, currentFormat, 110.0f);
        std::vector<int> scopeItems = BuildScopeFormatList(
            ctx->writableFormats, ctx->formatScope, currentFormat);
        ImGui::SameLine();
        {
            // Item 0 = same as source, then the scoped writable formats.
            const int itemCount = 1 + static_cast<int>(scopeItems.size());
            std::string preview;
            if (currentFormat == 0)
            {
                preview = _T("Same as source");
            }
            else
            {
                preview = Format::MapFormatToString(currentFormat)
                    + FormatCapabilitySuffix(currentFormat);
            }
            ImGui::PushItemWidth(160);
            if (ImGui::BeginCombo("##animeRestoreOutputFormat",
                preview.c_str()))
            {
                for (int item = 0; item < itemCount; ++item)
                {
                    const int format = item == 0 ? 0 : scopeItems[
                        static_cast<size_t>(item - 1)];
                    const bool selected = currentFormat == format;
                    std::string label;
                    if (item == ctx->kSameFormatIdx)
                        label = _T("Same as source");
                    else
                    {
                        label = Format::MapFormatToString(format)
                            + FormatCapabilitySuffix(format);
                    }
                    if (ImGui::Selectable(label.c_str(), selected))
                    {
                        ctx->curFormatIdx = item == 0 ? ctx->kSameFormatIdx :
                            Format::GetFormatIndexIn(ctx->writableFormats,
                                format) + 1;
                    }
                    if (selected)
                        ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            ImGui::PopItemWidth();
        }

        // ---- Start / cancel ----
        ImGui::SeparatorText(_T("Dir Operation"));
        const bool hasInput = !job.settings.inputPath.empty();
        // Restore is GPU-only: an unavailable Anime4K environment blocks start.
        const bool startDisabled = running || !hasInput || !restoreAvailable;
        if (startDisabled)
            ImGui::BeginDisabled();
        if (ImGui::Button(_T("Start Restore"), ImVec2(200, 0)) && !running)
        {
            ctx->ProbeSourceInfo();
            if (ctx->haveSourceInfo)
            {
                job.settings.outputFormat = ctx->OutputFormat();
                job.settings.restoreMode =
                    static_cast<int>(kRestorePresets[ctx->presetIdx].mode);
                job.Start();
            }
        }
        if (startDisabled)
            ImGui::EndDisabled();

        if (running)
        {
            ImGui::SameLine();
            if (ImGui::Button(_T("Cancel"), ImVec2(200, 0)))
            {
                job.Cancel();
                job.Join();
            }
        }

        if (!hasInput)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                _T("Select an input image first."));
        }

        // ---- Progress / result ----
        ImGui::SeparatorText(_T("Restore Result"));
        RestoreResult snapshot = job.SnapshotResult();
        if (running)
        {
            std::string phaseKey = snapshot.phaseKey.empty()
                ? std::string("Loading image...") : snapshot.phaseKey;
            ImGui::TextUnformatted(_T(phaseKey.c_str()));
            ImGui::ProgressBar(0.0f, ImVec2(-1.0f, 0.0f));
        }
        else if (snapshot.status == JOB_STATUS_SUCCESS)
        {
            ImGui::TextColored(ImVec4(0.45f, 0.9f, 0.45f, 1.0f), "%s",
                _T("Success"));
            ImGui::SameLine();
            ImGui::Text(_T("Restored: %d x %d"),
                snapshot.dstWidth, snapshot.dstHeight);
            ImGui::TextUnformatted(_T("Output"));
            ImGui::SameLine();
            ImGui::Text("%s", snapshot.outputPath.c_str());
        }
        else if (snapshot.status == JOB_STATUS_CANCELLED)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f), "%s",
                _T("Cancelled"));
        }
        else if (snapshot.status == JOB_STATUS_FAILED)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                _T("Failed"));
            ImGui::SameLine();
            ImGui::Text("%s", snapshot.errorMessage.c_str());
        }

        ImGui::End();
    }

} // namespace Application
