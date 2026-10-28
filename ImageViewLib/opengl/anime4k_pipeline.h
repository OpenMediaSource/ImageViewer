#ifndef ANIME4K_PIPELINE_H
#define ANIME4K_PIPELINE_H

#include <string>

// Internal Anime4K pipeline. Not part of the public ImageGL API.
namespace Anime4KPipeline {

void ConfigureFromEnv();
void ResetConfig();
void Shutdown();

bool IsAvailable();
const char* LastError();
void SetLastError(const std::string& error);

// Assumes a current OpenGL 3.3+ context.
int Scale(const unsigned char* srcRgba, int srcW, int srcH,
          unsigned char* dstRgba, int dstW, int dstH);

} // namespace Anime4KPipeline

#endif // ANIME4K_PIPELINE_H
