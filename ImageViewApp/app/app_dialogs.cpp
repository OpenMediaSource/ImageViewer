#include "app_common.h"
#include "app_config.h"
#include "app_dialogs.h"
#include "plugin_perf.h"

namespace Application
{
    void RenderColorPicker(bool* isOpen)
    {
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2 windowPos = ImVec2(frameSize.x * 0.5f, frameSize.y * 0.1f);
        ImVec2 windowSize = ImVec2(frameSize.x * 0.2f, frameSize.y * 0.2f);
        ImGui::SetNextWindowPos(windowPos, ImGuiCond_Once);
        ImGui::SetNextWindowSize(windowSize, ImGuiCond_FirstUseEver);
        static ImVec4 color = ImVec4(114.0f / 255.0f, 144.0f / 255.0f, 154.0f / 255.0f, 255.0f / 255.0f);
        {
            char winBuf[64]; snprintf(winBuf, sizeof(winBuf), "%s##colorPicker", _T("ColorPicker"));
            ImGui::Begin(winBuf, isOpen);
        }
        IMGUI_APP_MARKER("Tools/ColorPicker");
        float w = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.y) * 0.5f;
        ImGui::SetNextItemWidth(w);
        ImGui::ColorPicker3("##MyColor##1", (float*)&color,
            ImGuiColorEditFlags_PickerHueBar | ImGuiColorEditFlags_NoSidePreview |
            ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoAlpha);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(w);
        ImGui::ColorPicker3("##MyColor##2", (float*)&color,
            ImGuiColorEditFlags_PickerHueWheel | ImGuiColorEditFlags_NoSidePreview |
            ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoAlpha);
        ImGui::Spacing();
        ImGui::SetNextItemWidth(w * 1.8f);
        ImGui::ColorEdit4("HEX##0", (float*)&color,
            ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_InputRGB | ImGuiColorEditFlags_DisplayHex);
        ImGui::SetNextItemWidth(w * 1.8f);
        ImGui::DragFloat4("RGB##1", (float*)&color, 0.01f, 0.0f, 1.0f, "%.3f", ImGuiSliderFlags_ColorMarkers);
        static ImVec4 colorHsv(0.23f, 1.0f, 1.0f, 1.0f); // Stored as HSV!
        ImGui::ColorConvertRGBtoHSV(
            color.x, color.y, color.z,
            colorHsv.x, colorHsv.y, colorHsv.z
        );
        ImGui::SetNextItemWidth(w * 1.8f);
        ImGui::ColorEdit4("HSV##1", (float*)&colorHsv,
            ImGuiColorEditFlags_DisplayHSV | ImGuiColorEditFlags_InputHSV | ImGuiColorEditFlags_Float);
        ImGui::End();
    }

    void RenderAboutWindow(bool* openFlag)
    {
        char winBuf[64];
        snprintf(winBuf, sizeof(winBuf), "%s##about", _T("About ImageViewer"));
        if (!ImGui::Begin(winBuf, openFlag, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::End();
            return;
        }
        IMGUI_APP_MARKER("Help/About ImageViewer");
        // Version + short commit: enough to identify the exact build in a bug
        // report without asking the user to dig through archive names.
        ImGui::Text("ImageViewer v%s (%s)",
            IMAGEVIEWER_VERSION_STRING, IMAGEVIEWER_GIT_COMMIT);

        ImGui::Separator();
        ImGui::TextLinkOpenURL(_T("Donate"), AppLinks::kDonateUrl);
        ImGui::End();
    }

    // Format wall-clock microseconds (Unix epoch) as local HH:MM:SS.mmm.
    static void FormatWallClockUs(long long us, char* buf, size_t bufSize)
    {
        time_t seconds = static_cast<time_t>(us / 1000000LL);
        int millis = static_cast<int>((us % 1000000LL) / 1000LL);
        if (millis < 0) millis = 0;
        struct tm localTm = {};
#ifdef _WIN32
        localtime_s(&localTm, &seconds);
#else
        localtime_r(&seconds, &localTm);
#endif
        snprintf(buf, bufSize, "%02d:%02d:%02d.%03d",
                 localTm.tm_hour, localTm.tm_min, localTm.tm_sec, millis);
    }

    void RenderPerfWindow(bool* openFlag)
    {
        if (!ImGui::Begin(_T("Perf Stats"), openFlag))
        {
            ImGui::End();
            return;
        }

        // Collection and trace export are controlled here so the window is
        // the single place to manage performance monitoring.
        bool statsOn = ImageUtils::PerfIsEnabled() != 0;
        if (ImGui::Checkbox(_T("Enable Perf Stats"), &statsOn))
        {
            ImageUtils::PerfSetEnabled(statsOn ? 1 : 0);
            GetAppContext().perfStats = statsOn;
        }
        ImGui::SameLine();
        bool traceOn = ImageUtils::PerfTraceIsActive() != 0;
        if (ImGui::Checkbox(_T("Export to File"), &traceOn))
        {
            if (traceOn)
            {
                if (ImageUtils::PerfTraceStart("perf_trace.json") != 0)
                    traceOn = false;
            }
            else
            {
                ImageUtils::PerfTraceStop();
            }
            GetAppContext().perfTraceRec = traceOn;
        }

        ImGui::Text("Stats: %s | Trace: %s%s",
                    ImageUtils::PerfIsEnabled() ? "ON" : "OFF",
                    ImageUtils::PerfTraceIsActive() ? "recording -> perf_trace.json" : "off",
                    "");
        ImGui::SameLine();
        if (ImGui::SmallButton(_T("Reset")))
            ImageUtils::PerfReset();

        const int kMaxRows = 512;
        static ImageUtils::PerfEvent events[kMaxRows];
        int count = ImageUtils::PerfGetEvents(events, kMaxRows);

        if (ImGui::BeginTable("perfEvents", 5,
                              ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                              ImGuiTableFlags_ScrollY,
                              ImVec2(0, 0)))
        {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn(_T("Index"), ImGuiTableColumnFlags_WidthFixed, 60.0f);
            ImGui::TableSetupColumn(_T("Name"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(_T("Start"), ImGuiTableColumnFlags_WidthFixed, 110.0f);
            ImGui::TableSetupColumn(_T("End"), ImGuiTableColumnFlags_WidthFixed, 110.0f);
            ImGui::TableSetupColumn(_T("Duration (ms)"), ImGuiTableColumnFlags_WidthFixed, 90.0f);
            ImGui::TableHeadersRow();
            for (int i = 0; i < count; ++i)
            {
                char startBuf[32];
                char endBuf[32];
                FormatWallClockUs(events[i].startUs, startBuf, sizeof(startBuf));
                FormatWallClockUs(events[i].endUs, endBuf, sizeof(endBuf));
                const double durationMs =
                    (events[i].endUs - events[i].startUs) / 1000.0;
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0); ImGui::Text("%llu", (unsigned long long)events[i].index);
                ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(events[i].name);
                ImGui::TableSetColumnIndex(2); ImGui::TextUnformatted(startBuf);
                ImGui::TableSetColumnIndex(3); ImGui::TextUnformatted(endBuf);
                ImGui::TableSetColumnIndex(4); ImGui::Text("%.3f", durationMs);
            }
            if (count == 0)
            {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextDisabled(_T("no events yet - operate with Perf Stats or Export to File on"));
            }
            ImGui::EndTable();
        }

        ImGui::Separator();
        if (ImGui::CollapsingHeader(_T("Plugin performance"),
                ImGuiTreeNodeFlags_DefaultOpen))
        {
            RenderPluginPerfSection();
        }
        ImGui::End();
    }
}
