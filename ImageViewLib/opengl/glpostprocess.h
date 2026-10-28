#ifndef GLPOSTPROCESS_H
#define GLPOSTPROCESS_H

#include "glbackend.h"
#include "gldenoise.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Sharpening algorithm exposed by the video post-processing stage.
 */
typedef enum GlSharpenMode
{
    GL_SHARPEN_OFF = 0,
    GL_SHARPEN_DEBLUR_ORIGINAL = 1,
    GL_SHARPEN_DEBLUR_DOG = 2
} GlSharpenMode;

/**
 * @brief Configuration for the GPU video post-processing stage.
 *
 * Set struct_size to sizeof(GlVideoPostConfig) (0 is also accepted). Strings
 * are copied by GlVideoPostProcessConfigure().
 *
 * The built-in chain runs denoise first, then sharpening. When chain is
 * non-empty it overrides denoise/sharpen and runs in the given order. The
 * chain must preserve the image dimensions.
 */
typedef struct GlVideoPostConfig
{
    int struct_size;
    int enabled;
    GlDenoiseMode denoise;
    GlSharpenMode sharpen;
    const char* chain;
    GlGpuBackend backend;
    int max_texture_mb;
    int debug_log;
} GlVideoPostConfig;

int GlVideoPostProcessConfigure(const GlVideoPostConfig* config);
int GlVideoPostProcessGetConfig(GlVideoPostConfig* out);
void GlVideoPostProcessResetConfig(void);

bool GlVideoPostProcessIsAvailable(void);
const char* GlVideoPostProcessLastError(void);

/**
 * @brief Run the configured video post-processing stage on RGBA8 pixels.
 *
 * Source and destination must have the same dimensions. The implementation
 * acquires the headless OpenGL context when necessary.
 *
 * @return 0 on success, -1 on failure/disabled.
 */
int GlVideoPostProcess(const unsigned char* src, int width, int height,
                       unsigned char* dst);

#ifdef __cplusplus
}
#endif

#endif // GLPOSTPROCESS_H
