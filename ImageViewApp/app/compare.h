#ifndef APP_COMPARE_H
#define APP_COMPARE_H

// Image Compare window — tabbed hex comparison.
//
// Each tab owns two panes (left = A, right = B). A pane loads its own file
// via a file picker (or drag-and-drop) and shows the raw file bytes in a
// read-only hex editor; no image preview is rendered. Tabs can be added and
// closed independently. The bottom area reports the MD5 of each file's raw
// bytes (always available once the file loads) plus, when the file can also
// be probed and decoded, the PSNR between the two decoded RGBA buffers;
// otherwise the hex view still works and PSNR shows N/A.
//
// Only existing ImageViewLib interfaces are used (CalcPSNR, Mat access);
// file/std handling lives in the app layer.

#include "app.h"

namespace Application
{

// Lifecycle + per-frame rendering (implemented in compare.cpp).
// All three are no-ops when the compare window is not open.

/** @brief Open the compare window (idempotent). */
void OpenCompareWindow(AppContext* appCtx);

/** @brief Close the compare window, stopping and joining any worker. */
void CloseCompareWindow(AppContext* appCtx);

/** @brief Render the compare window; call every frame from RenderUi(). */
void RenderCompareWindow(AppContext *appCtx);

// ---- Compare window file bridge (implemented in image_loader.cpp) ----
// Decode any image file for a compare pane. No Viewer window is created and
// nothing is added to the recent-files list.
//
// outDisplay — owning Mat normalized for display (RGBA, or 1-channel gray).
// outOri     — owning Mat with the original-format data (hex view).
// outFormat  — the probed format tag (Format::IMAGE_FORMAT_*).
// outError   — localized failure description when false is returned.
//
// Any output pointer may be null. Safe to call from a worker thread.
bool LoadImageFileForCompare(const std::string &path,
                             Image::Mat *outDisplay, Image::Mat *outOri,
                             int *outFormat, std::string *outError);

// Decode a compare pane using explicit native-format settings (raw pixel
// formats such as YUV/RGB/GRAY/BAYER dumps, whose dimensions and format cannot
// be derived from the file). No probing is done; the caller supplies the
// width/height/format and the file size (used for the loader's size check;
// pass 0 to skip it). Same output-pointer semantics as the auto-probe overload.
bool LoadImageFileForCompare(const std::string &path,
                             int width, int height, int format,
                             unsigned long fileSize,
                             Image::Mat *outDisplay, Image::Mat *outOri,
                             int *outFormat, std::string *outError);

// ---- Drag-and-drop bridge (implemented in compare.cpp) ----
// Route dropped files to the active compare tab while Compare Mode is active.
// A single file goes to the pane under the drop point (dropX/dropY in window
// coordinates); when two or more files are dropped, the first two fill A and
// B. Returns true when the drop was consumed by the compare window.
bool HandleCompareDrop(AppContext *appCtx,
                       const std::vector<std::string> &filePaths,
                       float dropX, float dropY);

} // namespace Application

#endif // APP_COMPARE_H
