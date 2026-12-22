#ifndef IMAGEVIEWER_APP_VIEWER_SESSION_H
#define IMAGEVIEWER_APP_VIEWER_SESSION_H

#include <string>

namespace Application
{
    struct AppContext;

    void OpenImageFile(AppContext* appCtx, const std::string& filePath);
    void LoadFilesFromFileList();
}

#endif
