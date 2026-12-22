#ifndef IMAGEVIEWER_APP_UI_COMMON_H
#define IMAGEVIEWER_APP_UI_COMMON_H

#include "imgui_notify.h"

namespace Application
{
    void AppNoticeMessage(const char* title, const char* content,
        ImGuiToastType type, int duration);
}

#endif
