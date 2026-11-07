#ifndef _IMAGE_SVG_H_
#define _IMAGE_SVG_H_

#include "imagebuffer.h"

/**
 * Read an SVG (XML vector graphics) file and rasterize it to RGBA pixels.
 *
 * Uses the bundled nanosvg parser/rasterizer.  The image is rendered at its
 * intrinsic size (1:1 scale; CSS units are converted to px by nanosvg).
 * Output is 4-channel RGBA and owns its pixels through ImageBuffer::owner.
 *
 * @param filename  Input SVG file path.
 * @param out       [out] Rasterized RGBA pixels.
 * @return          true on success, false on error.
 */
bool SvgRead(const char* filename, Image::ImageBuffer& out);

#endif
