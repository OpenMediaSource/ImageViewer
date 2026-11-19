#ifndef IMAGEVIEW_APP_FORMAT_SCOPE_H
#define IMAGEVIEW_APP_FORMAT_SCOPE_H

#include <string>
#include <vector>

#include "imageformat.h"

namespace Application
{
    enum FormatScope
    {
        FORMAT_SCOPE_NORMAL,
        FORMAT_SCOPE_YUV,
        FORMAT_SCOPE_RGB,
        FORMAT_SCOPE_GRAY,
        FORMAT_SCOPE_BAYER,
        FORMAT_SCOPE_COUNT
    };

    int FormatScopeForFormat(int format);

    bool FormatMatchesScope(int format, int scope);

    const char* FormatScopeKey(int scope);

    std::vector<int> BuildScopeFormatList(
        const std::vector<int>& formats,
        int scope,
        int currentFormat);

    bool RenderFormatScopeCombo(
        const char* id,
        int* scope,
        const std::vector<int>& formats,
        int currentFormat,
        float width);
}

#endif // IMAGEVIEW_APP_FORMAT_SCOPE_H
