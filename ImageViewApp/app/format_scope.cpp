#include "format_scope.h"

#include "imgui.h"

#include "i18n.h"

namespace Application
{
    namespace
    {
        bool IsYuvScopeFormat(int format)
        {
            return Format::IsYUVFormat(format) ||
                format == Format::IMAGE_FORMAT_AI44;
        }
    }

    int FormatScopeForFormat(int format)
    {
        if (Format::IsNormalFormat(format))
            return FORMAT_SCOPE_NORMAL;
        if (IsYuvScopeFormat(format))
            return FORMAT_SCOPE_YUV;
        if (Format::IsRGBFormat(format))
            return FORMAT_SCOPE_RGB;
        if (Format::IsGRAYFormat(format))
            return FORMAT_SCOPE_GRAY;
        if (Format::IsRAWFormat(format))
            return FORMAT_SCOPE_BAYER;
        return FORMAT_SCOPE_NORMAL;
    }

    bool FormatMatchesScope(int format, int scope)
    {
        if (format == Format::IMAGE_FORMAT_NONE)
            return false;

        switch (scope)
        {
        case FORMAT_SCOPE_NORMAL:
            return Format::IsNormalFormat(format);
        case FORMAT_SCOPE_YUV:
            return IsYuvScopeFormat(format);
        case FORMAT_SCOPE_RGB:
            return Format::IsRGBFormat(format);
        case FORMAT_SCOPE_GRAY:
            return Format::IsGRAYFormat(format);
        case FORMAT_SCOPE_BAYER:
            return Format::IsRAWFormat(format);
        default:
            return true;
        }
    }

    const char* FormatScopeKey(int scope)
    {
        switch (scope)
        {
        case FORMAT_SCOPE_NORMAL:
            return "Image Files";
        case FORMAT_SCOPE_YUV:
            return "YUV Images";
        case FORMAT_SCOPE_RGB:
            return "RGB Images";
        case FORMAT_SCOPE_GRAY:
            return "Gray Images";
        case FORMAT_SCOPE_BAYER:
            return "Bayer Images";
        default:
            return "Image Files";
        }
    }

    std::vector<int> BuildScopeFormatList(
        const std::vector<int>& formats,
        int scope,
        int currentFormat)
    {
        std::vector<int> items;
        items.reserve(formats.size());

        bool currentInFormats = false;
        for (int format : formats)
        {
            if (format == currentFormat)
            {
                currentInFormats = true;
                break;
            }
        }

        if (currentInFormats && !FormatMatchesScope(currentFormat, scope))
            items.push_back(currentFormat);

        for (int format : formats)
        {
            if (FormatMatchesScope(format, scope))
                items.push_back(format);
        }

        return items;
    }

    bool RenderFormatScopeCombo(
        const char* id,
        int* scope,
        const std::vector<int>& formats,
        int currentFormat,
        float width)
    {
        bool available[FORMAT_SCOPE_COUNT] = {};
        for (int format : formats)
        {
            for (int candidate = 0; candidate < FORMAT_SCOPE_COUNT; ++candidate)
            {
                if (FormatMatchesScope(format, candidate))
                    available[candidate] = true;
            }
        }

        int firstAvailable = -1;
        for (int candidate = 0; candidate < FORMAT_SCOPE_COUNT; ++candidate)
        {
            if (available[candidate])
            {
                firstAvailable = candidate;
                break;
            }
        }
        if (firstAvailable < 0)
            return false;

        if (*scope < 0 || *scope >= FORMAT_SCOPE_COUNT || !available[*scope])
        {
            int fallback = FormatScopeForFormat(currentFormat);
            *scope = (fallback >= 0 && fallback < FORMAT_SCOPE_COUNT &&
                available[fallback]) ? fallback : firstAvailable;
        }

        bool changed = false;
        if (width != 0.0f)
            ImGui::SetNextItemWidth(width);
        if (ImGui::BeginCombo(id, _T(FormatScopeKey(*scope)),
            ImGuiComboFlags_HeightSmall))
        {
            for (int candidate = 0; candidate < FORMAT_SCOPE_COUNT; ++candidate)
            {
                if (!available[candidate])
                    continue;

                const bool selected = (*scope == candidate);
                if (ImGui::Selectable(_T(FormatScopeKey(candidate)), selected))
                {
                    *scope = candidate;
                    changed = true;
                }
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("%s", _T(
                "Filters the format list by image family. The current format "
                "remains visible even when it belongs to another family."));
        }
        return changed;
    }
}
