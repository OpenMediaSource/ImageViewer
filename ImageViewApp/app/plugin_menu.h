#ifndef IMAGEVIEWER_APP_PLUGIN_MENU_H
#define IMAGEVIEWER_APP_PLUGIN_MENU_H

#include <string>

namespace Application
{
    void InvalidatePluginLicense(const std::string& pluginId);
    void RenderPluginMenu();
}

#endif
