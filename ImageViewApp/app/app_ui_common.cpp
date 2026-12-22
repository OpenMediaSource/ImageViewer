#include "app_common.h"
#include "app_ui_common.h"

namespace Application
{
    void AppNoticeMessage(const char* title, const char* content, ImGuiToastType type, int duration)
    {
        ImGuiToast toast(type, duration);
        toast.set_title(title);
        toast.set_content(content);
        ImGui::InsertNotification(toast);
    }
    void HelpMarker(const char* desc)
    {
        ImGui::TextDisabled("(?)");
        if (ImGui::BeginItemTooltip())
        {
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
            ImGui::TextUnformatted(desc);
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
    }
    const char* FormatCapabilitySuffix(int format)
    {
        bool readable = Format::IsFormatReadable(format);
        bool writable = Format::IsFormatWritable(format);
        if (readable && writable) return " (RW)";
        if (readable)             return " (R)";
        if (writable)             return " (W)";
        return "";
    }
}
