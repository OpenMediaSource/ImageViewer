// Super Resolution mode — ImGui panel only.
//
// The worker lives in superres_job.cpp (Anime4K / ImageGL::GlScale); this file
// never touches the image pipeline directly.

#include "superres.h"

#include "imgui.h"

#include "app.h"
#include "file_dialog_utils.h"
#include "i18n.h"

#include "glscale.h"
#include "imageformat.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"

#include <cstdio>

namespace Application
{
    namespace
    {
        const char* const kPresetNames[] = {
            "hq-a", "hq-b", "hq-c", "hq-d", "fast-a", "fast-b", "fast-c", "fast-d"
        };

        // Anime4K can only upscale to a 2x/4x factor: sources wider or taller
        // than half the 4K box fall back to a bicubic fit.
        bool IsSourceUpscalable(int srcW, int srcH)
        {
            int dstW = 0, dstH = 0;
            ComputeSuperResTargetSize(srcW, srcH, dstW, dstH);
            return static_cast<long long>(dstW) >=
                       static_cast<long long>(srcW) * 2 &&
                static_cast<long long>(dstH) >=
                       static_cast<long long>(srcH) * 2;
        }
    }

    void SuperResContext::ProbeSourceInfo()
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

    int SuperResContext::OutputFormat() const
    {
        if (curFormatIdx > 0 &&
            curFormatIdx <= static_cast<int>(writableFormats.size()))
        {
            return writableFormats[curFormatIdx - 1];
        }
        return 0; // same as source
    }

    SuperResContext* CreateSuperResContext(
        const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats)
    {
        SuperResContext* ctx = new SuperResContext();
        ctx->supportedFormats = supportedFormats;
        ctx->writableFormats = writableFormats;
        return ctx;
    }

    void DestroySuperResContext(SuperResContext*& ctx)
    {
        if (!ctx)
            return;
        ctx->job.Cancel();
        ctx->job.Join();
        // Restore the global Anime4K configuration so other GPU paths keep
        // their default (disabled) state.
        ImageGL::GlScaleResetConfig();
        delete ctx;
        ctx = nullptr;
    }

    void RenderSuperResWindow(SuperResContext* ctx)
    {
        if (!ctx)
            return;
        SuperResJob& job = ctx->job;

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
        snprintf(windowLabel, sizeof(windowLabel), "%s##superRes",
            _T("Super Resolution"));
        if (!ImGui::Begin(windowLabel, nullptr, flags))
        {
            ImGui::End();
            return;
        }

        const bool anime4KAvailable = ImageGL::GlScaleIsAvailable();

        // ---- Input image ----
        ImGui::SeparatorText(_T("Input"));
        ImGui::TextUnformatted(_T("Input Image"));
        ImGui::SameLine();
        char inputBuf[512] = {};
        strncpy(inputBuf, job.settings.inputPath.c_str(),
            sizeof(inputBuf) - 1);
        ImGui::PushItemWidth(430);
        if (ImGui::InputText("##superResInputPath", inputBuf,
            sizeof(inputBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            job.settings.inputPath = inputBuf;
            ctx->ProbeSourceInfo();
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##superResInput")))
        {
            IGFD::FileDialogConfig config;
            std::string lastSlash = job.settings.inputPath;
            const size_t slash = lastSlash.find_last_of("/\\");
            config.path = (slash == std::string::npos)
                ? "." : lastSlash.substr(0, slash);
            config.countSelectionMax = 1;
            ImGuiFileDialog::Instance()->OpenDialog(
                "SuperResImageDlgKey", _T("Choose File"), ".*", config);
        }
        if (ImGuiFileDialog::Instance()->IsOpened("SuperResImageDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("SuperResImageDlgKey",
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

        // ---- Source info / target preview ----
        ImGui::SeparatorText(_T("Source"));
        if (ctx->haveSourceInfo)
        {
            ImGui::Text(_T("Source: %d x %d (%s)"), ctx->srcW, ctx->srcH,
                Format::MapFormatToString(ctx->srcFormat).c_str());
            int dstW = 0, dstH = 0;
            ComputeSuperResTargetSize(ctx->srcW, ctx->srcH, dstW, dstH);
            ImGui::SameLine();
            ImGui::Text(_T("Target Size: %d x %d"), dstW, dstH);
            if (!IsSourceUpscalable(ctx->srcW, ctx->srcH))
            {
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f), "%s",
                    _T("CPU bicubic fallback"));
            }
        }
        else
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                ctx->sourceError.c_str());
        }

        // ---- Anime4K settings ----
        ImGui::SeparatorText(_T("Super Resolution"));
        ImGui::TextUnformatted(_T("Preset"));
        ImGui::SameLine();
        static int presetIdx = 0;
        ImGui::PushItemWidth(140);
        ImGui::Combo("##superResPreset", &presetIdx, kPresetNames,
            IM_COUNTOF(kPresetNames));
        ImGui::PopItemWidth();
        if (!anime4KAvailable)
        {
            ImGui::SameLine();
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
        if (ImGui::InputText("##superResOutputDir", outputDirBuf,
            sizeof(outputDirBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            job.settings.outputDir = outputDirBuf;
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##superResOutput")))
        {
            IGFD::FileDialogConfig config;
            config.path = job.settings.outputDir.empty()
                ? "." : job.settings.outputDir;
            ImGuiFileDialog::Instance()->OpenDialog("SuperResOutputDirDlgKey",
                _T("Choose Directory"), nullptr, config);
        }
        if (ImGuiFileDialog::Instance()->IsOpened("SuperResOutputDirDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("SuperResOutputDirDlgKey",
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                job.settings.outputDir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
            }
            ImGuiFileDialog::Instance()->Close();
        }
        ImGui::SameLine();
        ImGui::InputInt("##superResMaxTextureMb", &job.settings.maxTextureMb);

        ImGui::TextUnformatted(_T("Output Format"));
        ImGui::SameLine();
        if (ctx->curFormatIdx >= 1 +
            static_cast<int>(ctx->writableFormats.size()))
            ctx->curFormatIdx = ctx->kSameFormatIdx;
        const int currentFormat = ctx->OutputFormat();
        RenderFormatScopeCombo("##superResScope", &ctx->formatScope,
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
            if (ImGui::BeginCombo("##superResOutputFormat", preview.c_str()))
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
        // Anime4K unavailable only blocks start for sources that would need
        // the GPU path; below-1080p sources can still use the bicubic fit.
        const bool needsAnime4K = ctx->haveSourceInfo
            && IsSourceUpscalable(ctx->srcW, ctx->srcH);
        const bool startDisabled = running || !hasInput
            || (!anime4KAvailable && needsAnime4K);
        if (startDisabled)
            ImGui::BeginDisabled();
        if (ImGui::Button(_T("Start Upscale"), ImVec2(200, 0)) && !running)
        {
            ctx->ProbeSourceInfo();
            job.settings.outputFormat = ctx->OutputFormat();
            job.settings.preset = kPresetNames[presetIdx];
            job.Start();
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
        ImGui::SeparatorText(_T("Upscale Result"));
        SuperResResult snapshot = job.SnapshotResult();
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
            ImGui::Text(_T("Scaled: %d x %d (%s)"),
                snapshot.dstWidth, snapshot.dstHeight,
                snapshot.usedAnime4K ? "Anime4K" : _T("CPU bicubic fallback"));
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
