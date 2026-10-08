#ifndef APP_COMPARE_H
#define APP_COMPARE_H

// Image Compare window — Verify mode: file bytes + MD5 + decoded pixels.
// (Framework ready for further view modes: SBS / Wipe / Blend / Diff.)

#include "app.h"

namespace Application
{

// Lifecycle + per-frame rendering (implemented in compare.cpp).
// All three are no-ops when the compare window is not open.

/** @brief Open the compare window (idempotent). */
void OpenCompareWindow(AppContext* APPCtx);

/** @brief Close the compare window, stopping and joining any worker. */
void CloseCompareWindow(AppContext* APPCtx);

/** @brief Render the compare window; call every frame from RenderUi(). */
void RenderCompareWindow(AppContext *APPCtx);

// ---- Compare window data bridge (implemented in app.cpp) ----
// One entry per currently open image window, for the A/B selectors.
struct CompareImageEntry
{
    int slot; // index into AppContext::imageContext
    int imageID;
    std::string fileName;
    bool loaded; // async load finished
};
std::vector<CompareImageEntry> QueryOpenImages(AppContext *APPCtx);
// Snapshot one image window for comparison: path is copied, the Mat is
// shallow-copied (shared pixel data stays alive after window close).
// Returns false when the slot is invalid/closed.
bool QueryImageForCompare(AppContext *APPCtx, int slot,
                          std::string *outPath, NsImage::Mat *outImage, bool *outLoaded);

} // namespace Application

#endif // APP_COMPARE_H
