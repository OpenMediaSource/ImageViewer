#ifndef IMAGEVIEWER_VERSION_H
#define IMAGEVIEWER_VERSION_H

// Single source of truth for the product version.
// Bump these three numbers only; the string below, the CMake project version,
// the portable package name and the About/title bars are all derived from them.
// Release flow: bump here -> commit -> tag the commit "vX.Y.Z".
#define IMAGEVIEWER_VERSION_MAJOR 1
#define IMAGEVIEWER_VERSION_MINOR 1
#define IMAGEVIEWER_VERSION_PATCH 0

#define IMAGEVIEWER_STRINGIFY_IMPL(x) #x
#define IMAGEVIEWER_STRINGIFY(x) IMAGEVIEWER_STRINGIFY_IMPL(x)

#define IMAGEVIEWER_VERSION_STRING         \
    IMAGEVIEWER_STRINGIFY(IMAGEVIEWER_VERSION_MAJOR) "." \
    IMAGEVIEWER_STRINGIFY(IMAGEVIEWER_VERSION_MINOR) "." \
    IMAGEVIEWER_STRINGIFY(IMAGEVIEWER_VERSION_PATCH)

// Injected by CMake (git rev-parse --short HEAD). Falls back to "unknown" when
// building from an exported tarball without .git.
#ifndef IMAGEVIEWER_GIT_COMMIT
#define IMAGEVIEWER_GIT_COMMIT "unknown"
#endif

#endif
