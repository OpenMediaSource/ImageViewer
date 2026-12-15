#ifndef PLATFORM_PATHS_H
#define PLATFORM_PATHS_H

#include <string>

// Resolves the directories the app needs at run time without relying on the
// process working directory. This matters on macOS, where launching from Finder
// starts the process with CWD "/" — relative "appConfig.txt" / "imgui.ini"
// writes would land in the filesystem root.
namespace Platform
{
    // Directory containing the running executable. On macOS this is
    // ImageViewer.app/Contents/MacOS.
    std::string ExecutableDir();

    // Directory holding runtime resources such as the .lang files. Inside a
    // macOS app bundle this is Contents/Resources; elsewhere it is the
    // executable directory (the portable-package layout).
    std::string ResourceDir();

    // Directory holding user-writable state (appConfig.txt, imgui.ini). On
    // macOS this is ~/Library/Application Support/ImageViewer (created on
    // demand); on other platforms it stays "." to preserve the existing
    // relative-path behavior.
    std::string ConfigDir();

    // ConfigDir() + "/" + name, without a leading "./" for the relative case.
    std::string ConfigPath(const char* name);
}

#endif
