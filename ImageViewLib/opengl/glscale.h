#ifndef GLSCALE_H
#define GLSCALE_H

/**
 * @brief Check whether the optional GPU scaler is available.
 */
bool GlScaleIsAvailable();

/**
 * @brief Last GPU scaling error.
 */
const char* GlScaleLastError();

/**
 * @brief Run the configured GPU scaler on RGBA pixels.
 *
 * The implementation acquires the headless context when necessary and
 * restores the previous context on return. The configured backend currently
 * requires an exact 2x or 4x target.
 *
 * @return 0 on success, non-zero on failure/disabled.
 */
int GlScaleRgba(const unsigned char* srcRgba, int srcW, int srcH,
                unsigned char* dstRgba, int dstW, int dstH);

// Compatibility wrappers for existing callers.
bool GlAnime4KIsAvailable();
const char* GlAnime4KLastError();
int GlAnime4KScale(const unsigned char* srcRgba, int srcW, int srcH,
                   unsigned char* dstRgba, int dstW, int dstH);
void GlAnime4KResetConfig();

#endif // GLSCALE_H
