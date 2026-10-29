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

// Runs a single-pass process shader (process/*.frag) at the same size.
// Assumes a current OpenGL 3.3+ context.
int Process(const std::string& shader,
            const unsigned char* srcRgba, int width, int height,
            unsigned char* dstRgba, int maxTextureMb);

} // namespace Anime4KPipeline

#endif // ANIME4K_PIPELINE_H
