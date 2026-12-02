#ifndef IMAGEVIEW_APP_SPLIT_H
#define IMAGEVIEW_APP_SPLIT_H

// Per-image "Split Frames" window (Operation menu).
//
// Splits a native-format file that stores several raw frames back to back.
// The source file, width/height/format and the visual preview all come from
// the owning viewer window; this panel only configures output naming and runs
// the byte-range copy job.

namespace Application
{
    struct ImageContext;

    void RenderSplitWindow(ImageContext* imgCtx);

} // namespace Application

#endif // IMAGEVIEW_APP_SPLIT_H
