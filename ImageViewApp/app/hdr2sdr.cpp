#include "hdr2sdr.h"

#include "imgui.h"

#include "app.h"
#include "file_dialog_utils.h"
#include "i18n.h"

#include "imageplugin_client.h"
#include "imageformat.h"
#include "image.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"

#include <cstdio>
#include <cstring>

namespace Application
{
    namespace
    {
        bool IsHdrSourceFormat(int format)
        {
            return format == Format::IMAGE_FORMAT_HDR ||
                format == Format::IMAGE_FORMAT_HEIF ||
                format == Format::IMAGE_FORMAT_AVIF;
        }
    }

    void Hdr2SdrContext::ProbeSourceInfo()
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

        int width = 0;
        int height = 0;
        int channels = 0;
        int format = 0;
        unsigned long size = 0;
        if (Image::ImProbe(job.settings.inputPath, width, height,
            channels, format, size) != 0)
        {
            sourceError = _T("Unsupported source format");
            return;
        }
        if (width <= 0 || height <= 0 || !IsHdrSourceFormat(format))
        {
            sourceError = _T("Source is not a PQ/HLG HDR image");
            return;
        }

        haveSourceInfo = true;
        srcW = width;
        srcH = height;
        srcFormat = format;
    }

    Hdr2SdrContext* CreateHdr2SdrContext(
        const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats)
    {
        Hdr2SdrContext* ctx = new Hdr2SdrContext();
        ctx->supportedFormats = supportedFormats;
        for (size_t i = 0; i < writableFormats.size(); ++i)
        {
            if (Format::IsNormalFormat(writableFormats[i]))
                ctx->writableFormats.push_back(writableFormats[i]);
        }

        Plugins::ImagePluginClient& client = Plugins::GetImagePluginClient();
        ctx->toneMapAvailable =
            client.Initialize() && client.HasOp(IVP_OP_HDR2SDR);
        ctx->outputAvailable = !ctx->writableFormats.empty();

        if (ctx->outputAvailable)
        {
            const int pngIndex = Format::GetFormatIndexIn(
                ctx->writableFormats, Format::IMAGE_FORMAT_PNG);
            ctx->job.settings.outputFormat = pngIndex >= 0
                ? Format::IMAGE_FORMAT_PNG
                : ctx->writableFormats[0];
        }
        return ctx;
    }

    void DestroyHdr2SdrContext(Hdr2SdrContext*& ctx)
    {
        if (!ctx)
            return;
        ctx->job.Cancel();
        ctx->job.Join();
        delete ctx;
        ctx = nullptr;
    }

    void RenderHdr2SdrWindow(Hdr2SdrContext* ctx)
    {
        if (!ctx)
            return;
        Hdr2SdrJob& job = ctx->job;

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
        snprintf(windowLabel, sizeof(windowLabel), "%s##hdr2SdrConvert",
            _T("HDR to SDR"));
        if (!ImGui::Begin(windowLabel, nullptr, flags))
        {
            ImGui::End();
            return;
        }

        ImGui::SeparatorText(_T("Input"));
        ImGui::TextUnformatted(_T("Input Image"));
        ImGui::SameLine();
        char inputBuf[512] = {};
        strncpy(inputBuf, job.settings.inputPath.c_str(),
            sizeof(inputBuf) - 1);
        ImGui::PushItemWidth(430);
        if (ImGui::InputText("##hdr2SdrInputPath", inputBuf,
            sizeof(inputBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            job.settings.inputPath = inputBuf;
            ctx->ProbeSourceInfo();
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##hdr2SdrInput")))
        {
            IGFD::FileDialogConfig config;
            std::string lastSlash = job.settings.inputPath;
            const size_t slash = lastSlash.find_last_of("/\\");
            config.path = (slash == std::string::npos)
                ? "." : lastSlash.substr(0, slash);
            config.countSelectionMax = 1;
            ImGuiFileDialog::Instance()->OpenDialog(
                "Hdr2SdrImageDlgKey", _T("Choose File"),
                ".hdr,.heif,.heic,.avif", config);
        }
        if (ImGuiFileDialog::Instance()->IsOpened("Hdr2SdrImageDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("Hdr2SdrImageDlgKey",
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

        ImGui::SeparatorText(_T("Tone Mapping"));
        const char* operators[] = {
            _T("BT.2390"), _T("Reinhard"), _T("None")
        };
        ImGui::TextUnformatted(_T("Tone Mapping Operator"));
        ImGui::SameLine();
        ImGui::PushItemWidth(180);
        ImGui::Combo("##hdr2SdrOperator", &job.settings.tonemapOperator,
            operators, 3);
        ImGui::PopItemWidth();

        ImGui::TextUnformatted(_T("Target Nits"));
        ImGui::SameLine();
        ImGui::PushItemWidth(160);
        ImGui::InputFloat("##hdr2SdrTargetNits", &job.settings.targetNits,
            1.0f, 10.0f, "%.1f");
        ImGui::PopItemWidth();
        if (job.settings.targetNits < 1.0f)
            job.settings.targetNits = 1.0f;
        if (job.settings.targetNits > 10000.0f)
            job.settings.targetNits = 10000.0f;

        ImGui::TextUnformatted(_T("Source Peak (0 = auto)"));
        ImGui::SameLine();
        ImGui::PushItemWidth(160);
        ImGui::InputFloat("##hdr2SdrSourcePeak", &job.settings.sourcePeakNits,
            10.0f, 100.0f, "%.1f");
        ImGui::PopItemWidth();
        if (job.settings.sourcePeakNits < 0.0f)
            job.settings.sourcePeakNits = 0.0f;
        if (job.settings.sourcePeakNits > 10000.0f)
            job.settings.sourcePeakNits = 10000.0f;

        ImGui::TextUnformatted(_T("Exposure (EV)"));
        ImGui::SameLine();
        ImGui::PushItemWidth(160);
        ImGui::SliderFloat("##hdr2SdrExposure", &job.settings.exposure,
            -5.0f, 5.0f, "%.2f");
        ImGui::PopItemWidth();

        if (!ctx->toneMapAvailable)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                _T("HDR to SDR conversion is not available"));
        }
        if (!ctx->outputAvailable)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                _T("No writable formats available"));
        }

        ImGui::SeparatorText(_T("Dst Settings"));
        ImGui::TextUnformatted(_T("Output Directory"));
        ImGui::SameLine();
        char outputDirBuf[512] = {};
        strncpy(outputDirBuf, job.settings.outputDir.c_str(),
            sizeof(outputDirBuf) - 1);
        ImGui::PushItemWidth(430);
        if (ImGui::InputText("##hdr2SdrOutputDir", outputDirBuf,
            sizeof(outputDirBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            job.settings.outputDir = outputDirBuf;
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##hdr2SdrOutput")))
        {
            IGFD::FileDialogConfig config;
            config.path = job.settings.outputDir.empty()
                ? "." : job.settings.outputDir;
            ImGuiFileDialog::Instance()->OpenDialog(
                "Hdr2SdrOutputDirDlgKey",
                _T("Choose Directory"), nullptr, config);
        }
        if (ImGuiFileDialog::Instance()->IsOpened("Hdr2SdrOutputDirDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("Hdr2SdrOutputDirDlgKey",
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
        if (ImGui::BeginCombo("##hdr2SdrOutputFormat",
                Format::MapFormatToString(
                    job.settings.outputFormat).c_str()))
        {
            for (size_t i = 0; i < ctx->writableFormats.size(); ++i)
            {
                const int format = ctx->writableFormats[i];
                const bool selected =
                    format == job.settings.outputFormat;
                const std::string name = Format::MapFormatToString(format);
                if (ImGui::Selectable(name.c_str(), selected))
                    job.settings.outputFormat = format;
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        if (!job.settings.inputPath.empty())
        {
            ImGui::TextUnformatted(_T("Output"));
            ImGui::SameLine();
            const std::string preview = BuildHdr2SdrOutputPath(
                job.settings.inputPath, job.settings.outputDir,
                job.settings.outputFormat);
            ImGui::Text("%s", preview.c_str());
        }

        ImGui::SeparatorText(_T("Dir Operation"));
        const bool hasInput = !job.settings.inputPath.empty();
        const bool startDisabled = running || !hasInput ||
            !ctx->haveSourceInfo || !ctx->toneMapAvailable ||
            !ctx->outputAvailable;
        if (startDisabled)
            ImGui::BeginDisabled();
        if (ImGui::Button(_T("Start HDR to SDR"), ImVec2(200, 0))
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

        ImGui::SeparatorText(_T("SDR Result"));
        Hdr2SdrResult snapshot = job.SnapshotResult();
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
            ImGui::Text(_T("SDR: %d x %d"),
                snapshot.dstWidth, snapshot.dstHeight);
            if (snapshot.peakNits > 0.0f)
            {
                ImGui::SameLine();
                ImGui::Text(_T("Peak: %.0f nits"), snapshot.peakNits);
            }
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
