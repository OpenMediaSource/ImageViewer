// SDR to HDR10 mode - ImGui panel only.
//
// The worker lives in sdr2hdr_job.cpp (ImageGL::GlSdr2Hdr + HeifWriteHdrAvif); this
// file never touches the image pipeline directly.

#include "sdr2hdr.h"

#include "imgui.h"

#include "app.h"
#include "file_dialog_utils.h"
#include "i18n.h"

#include "glsdr2hdr.h"
#include "imageformat.h"
#include "imageheif.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"

#include <cstdio>
#include <cstring>

namespace Application
{
    void Sdr2HdrContext::ProbeSourceInfo()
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
        if (width <= 0 || height <= 0 || !Format::IsNormalFormat(format))
        {
            sourceError = _T("Unsupported source format");
            return;
        }

        haveSourceInfo = true;
        srcW = width;
        srcH = height;
        srcFormat = format;
    }

    Sdr2HdrContext* CreateSdr2HdrContext(
        const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats)
    {
        Sdr2HdrContext* ctx = new Sdr2HdrContext();
        ctx->supportedFormats = supportedFormats;
        ctx->writableFormats = writableFormats;
        ctx->hdrAvailable = ImageGL::GlSdr2HdrIsAvailable();
        ctx->avifAvailable = HeifHdrWriteSupported();
        return ctx;
    }

    void DestroySdr2HdrContext(Sdr2HdrContext*& ctx)
    {
        if (!ctx)
            return;
        ctx->job.Cancel();
        ctx->job.Join();
        // Restore the global HDR configuration so other GPU paths keep
        // their default (disabled) state.
        ImageGL::GlSdr2HdrResetConfig();
        delete ctx;
        ctx = nullptr;
    }

    void RenderSdr2HdrWindow(Sdr2HdrContext* ctx)
    {
        if (!ctx)
            return;
        Sdr2HdrJob& job = ctx->job;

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
        snprintf(windowLabel, sizeof(windowLabel), "%s##hdrConvert",
            _T("SDR to HDR"));
        if (!ImGui::Begin(windowLabel, nullptr, flags))
        {
            ImGui::End();
            return;
        }

        const bool hdrAvailable = ctx->hdrAvailable;
        const bool avifAvailable = ctx->avifAvailable;

        // ---- Input image ----
        ImGui::SeparatorText(_T("Input"));
        ImGui::TextUnformatted(_T("Input Image"));
        ImGui::SameLine();
        char inputBuf[512] = {};
        strncpy(inputBuf, job.settings.inputPath.c_str(),
            sizeof(inputBuf) - 1);
        ImGui::PushItemWidth(430);
        if (ImGui::InputText("##hdrInputPath", inputBuf,
            sizeof(inputBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            job.settings.inputPath = inputBuf;
            ctx->ProbeSourceInfo();
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##hdrInput")))
        {
            IGFD::FileDialogConfig config;
            std::string lastSlash = job.settings.inputPath;
            const size_t slash = lastSlash.find_last_of("/\\");
            config.path = (slash == std::string::npos)
                ? "." : lastSlash.substr(0, slash);
            config.countSelectionMax = 1;
            ImGuiFileDialog::Instance()->OpenDialog(
                "HdrImageDlgKey", _T("Choose File"), ".*", config);
        }
        if (ImGuiFileDialog::Instance()->IsOpened("HdrImageDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("HdrImageDlgKey",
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

        // ---- HDR settings ----
        ImGui::SeparatorText(_T("HDR Settings"));
        ImGui::TextUnformatted(_T("SDR White (nits)"));
        ImGui::SameLine();
        ImGui::PushItemWidth(160);
        ImGui::InputFloat("##hdr2SdrWhiteNits", &job.settings.sdrWhiteNits,
            1.0f, 10.0f, "%.1f");
        ImGui::PopItemWidth();
        if (job.settings.sdrWhiteNits < 1.0f)
            job.settings.sdrWhiteNits = 1.0f;

        ImGui::TextUnformatted(_T("Diffuse White (nits)"));
        ImGui::SameLine();
        ImGui::PushItemWidth(160);
        ImGui::InputFloat("##hdrDiffuseWhiteNits",
            &job.settings.diffuseWhiteNits, 1.0f, 10.0f, "%.1f");
        ImGui::PopItemWidth();
        if (job.settings.diffuseWhiteNits < 1.0f)
            job.settings.diffuseWhiteNits = 1.0f;

        ImGui::TextUnformatted(_T("Peak Brightness (nits)"));
        ImGui::SameLine();
        ImGui::PushItemWidth(160);
        ImGui::InputFloat("##hdrPeakNits", &job.settings.peakNits,
            10.0f, 100.0f, "%.1f");
        ImGui::PopItemWidth();
        if (job.settings.peakNits < 1.0f)
            job.settings.peakNits = 1.0f;
        if (job.settings.peakNits > 10000.0f)
            job.settings.peakNits = 10000.0f;

        ImGui::TextUnformatted(_T("Highlight Knee"));
        ImGui::SameLine();
        ImGui::PushItemWidth(160);
        ImGui::SliderFloat("##hdrHighlightKnee",
            &job.settings.highlightKnee, 0.0f, 1.0f, "%.2f");
        ImGui::PopItemWidth();

        ImGui::TextUnformatted(_T("Highlight Gamma"));
        ImGui::SameLine();
        ImGui::PushItemWidth(160);
        ImGui::SliderFloat("##hdrHighlightGamma",
            &job.settings.highlightGamma, 0.1f, 10.0f, "%.2f");
        ImGui::PopItemWidth();

        ImGui::TextUnformatted(_T("Quality"));
        ImGui::SameLine();
        ImGui::PushItemWidth(160);
        ImGui::SliderInt("##hdrQuality", &job.settings.quality, 0, 100);
        ImGui::PopItemWidth();

        ImGui::TextUnformatted(_T("Encoder Speed"));
        ImGui::SameLine();
        ImGui::PushItemWidth(160);
        ImGui::SliderInt("##hdrSpeed", &job.settings.speed, 0, 9);
        ImGui::PopItemWidth();

        if (!hdrAvailable)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                _T("HDR conversion is not available"));
        }
        if (!avifAvailable)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                _T("HDR AVIF output is not available"));
        }

        // ---- Output settings ----
        ImGui::SeparatorText(_T("Dst Settings"));
        ImGui::TextUnformatted(_T("Output Directory"));
        ImGui::SameLine();
        char outputDirBuf[512] = {};
        strncpy(outputDirBuf, job.settings.outputDir.c_str(),
            sizeof(outputDirBuf) - 1);
        ImGui::PushItemWidth(430);
        if (ImGui::InputText("##hdrOutputDir", outputDirBuf,
            sizeof(outputDirBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            job.settings.outputDir = outputDirBuf;
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##hdrOutput")))
        {
            IGFD::FileDialogConfig config;
            config.path = job.settings.outputDir.empty()
                ? "." : job.settings.outputDir;
            ImGuiFileDialog::Instance()->OpenDialog(
                "HdrOutputDirDlgKey",
                _T("Choose Directory"), nullptr, config);
        }
        if (ImGuiFileDialog::Instance()->IsOpened("HdrOutputDirDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("HdrOutputDirDlgKey",
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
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
        ImGui::TextUnformatted("AVIF (HDR10)");
        if (!job.settings.inputPath.empty())
        {
            ImGui::TextUnformatted(_T("Output"));
            ImGui::SameLine();
            const std::string preview = BuildSdr2HdrOutputPath(
                job.settings.inputPath, job.settings.outputDir);
            ImGui::Text("%s", preview.c_str());
        }

        // ---- Start / cancel ----
        ImGui::SeparatorText(_T("Dir Operation"));
        const bool hasInput = !job.settings.inputPath.empty();
        const bool startDisabled = running || !hasInput
            || !hdrAvailable || !avifAvailable;
        if (startDisabled)
            ImGui::BeginDisabled();
        if (ImGui::Button(_T("Start SDR to HDR"), ImVec2(200, 0))
            && !running)
        {
            ctx->ProbeSourceInfo();
            if (ctx->haveSourceInfo)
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
        ImGui::SeparatorText(_T("HDR Result"));
        Sdr2HdrResult snapshot = job.SnapshotResult();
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
            ImGui::Text(_T("HDR: %d x %d"),
                snapshot.dstWidth, snapshot.dstHeight);
            ImGui::SameLine();
            ImGui::Text(_T("Peak: %.0f nits"), snapshot.peakNits);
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
