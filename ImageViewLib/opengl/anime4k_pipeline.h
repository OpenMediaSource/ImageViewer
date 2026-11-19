#ifndef ANIME4K_PIPELINE_H
#define ANIME4K_PIPELINE_H

#include <cstdint>
#include <string>
#include <vector>

// Internal Anime4K pipeline. Not part of the public ImageGL API.
namespace Anime4KPipeline {

// Backends mirror GlGpuBackend in glbackend.h.
enum class Backend
{
    Auto = 0,
    Anime4K = 1,
    Cpu = 2
};

struct Config
{
    bool enabled = false;
    std::string preset = "off";
    std::vector<std::string> chain;
    Backend backend = Backend::Auto;
    bool allowApproximate = false;
    int maxTextureMb = 0;
    uint64_t version = 0;
};

void SetConfig(const Config& config);
Config GetConfig();
void ResetConfig();
void Shutdown();

bool IsAvailable();
bool IsKnownPreset(const std::string& name);
bool HasShader(const std::string& name);
bool HasProcessShader(const std::string& name);

const char* LastError();
void SetLastError(const std::string& error);

// Assumes a current OpenGL 3.3+ context.
int Scale(const unsigned char* srcRgba, int srcW, int srcH,
          unsigned char* dstRgba, int dstW, int dstH);

// Runs a same-size shader chain (denoise, deblur, custom filters). The chain
// must not change the image dimensions. Assumes a current OpenGL 3.3+ context.
int Filter(const std::vector<std::string>& chain,
           const unsigned char* srcRgba, int width, int height,
           unsigned char* dstRgba, int maxTextureMb);

// Optional RGBA overlay used by the watermark process shader. Coordinates use
// the top-left origin; center_y is converted to the shader's bottom-left UV
// space internally.
struct ProcessOverlay
{
    const unsigned char* overlay_rgba = nullptr;
    int overlay_width = 0;
    int overlay_height = 0;
    float overlay_color[3] = { 1.0f, 1.0f, 1.0f };
    float overlay_opacity = 1.0f;
    float overlay_center_x = 0.5f;
    float overlay_center_y = 0.5f;
    float overlay_height_fraction = 0.15f;
    float overlay_rotation_degrees = 0.0f;
    int overlay_tile = 0;
    float overlay_tile_spacing = 0.25f;
};

// Runs a single-pass process shader (process/*.frag) at the same size.
// Assumes a current OpenGL 3.3 context. When overlay is non-null and contains
// RGBA data, it is bound as the "watermark" sampler and the watermark uniforms
// are set.
int Process(const std::string& shader,
            const unsigned char* srcRgba, int width, int height,
            unsigned char* dstRgba, int maxTextureMb,
            const ProcessOverlay* overlay = nullptr);

} // namespace Anime4KPipeline

#endif // ANIME4K_PIPELINE_H
