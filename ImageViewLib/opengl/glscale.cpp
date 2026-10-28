#include "glscale.h"
#include "anime4k_pipeline.h"
#include "glheadless.h"
#include "gl_debug.h"

#include <mutex>

namespace {

std::once_flag g_shutdownHookOnce;

void ShutdownScaleBackend()
{
    Anime4KPipeline::ResetConfig();
    Anime4KPipeline::Shutdown();
}

void EnsureShutdownHook()
{
    std::call_once(g_shutdownHookOnce, []() {
        if (!GlRegisterContextShutdownHook(&ShutdownScaleBackend)) {
            GlLog("[Scale] failed to register context shutdown hook\n");
        }
    });
}

} // namespace

bool GlScaleIsAvailable()
{
    EnsureShutdownHook();
    return Anime4KPipeline::IsAvailable();
}

const char* GlScaleLastError()
{
    return Anime4KPipeline::LastError();
}

int GlScaleRgba(const unsigned char* srcRgba, int srcW, int srcH,
                unsigned char* dstRgba, int dstW, int dstH)
{
    EnsureShutdownHook();
    GlLog("[Scale] GlScaleRgba src=%p %dx%d dst=%p %dx%d\n",
          static_cast<const void*>(srcRgba), srcW, srcH,
          static_cast<void*>(dstRgba), dstW, dstH);

    if (srcRgba == nullptr || dstRgba == nullptr ||
        srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) {
        Anime4KPipeline::SetLastError("invalid Anime4K image arguments");
        GlLog("[Scale] invalid arguments\n");
        return -1;
    }

    GlHeadlessScope context;
    if (!context.IsValid()) {
        Anime4KPipeline::SetLastError(
            "failed to initialize headless OpenGL context");
        GlLog("[Scale] headless context initialization failed\n");
        return -1;
    }
    if (!GlHeadlessSupportsGL33()) {
        Anime4KPipeline::SetLastError("Anime4K requires OpenGL 3.3");
        GlLog("[Scale] headless context does not support GL 3.3\n");
        return -1;
    }

    const int result = Anime4KPipeline::Scale(
        srcRgba, srcW, srcH, dstRgba, dstW, dstH);
    GlLog("[Scale] GlScaleRgba result=%d error='%s'\n",
          result, result == 0 ? "" : Anime4KPipeline::LastError());
    return result;
}

bool GlAnime4KIsAvailable()
{
    return GlScaleIsAvailable();
}

const char* GlAnime4KLastError()
{
    return GlScaleLastError();
}

int GlAnime4KScale(const unsigned char* srcRgba, int srcW, int srcH,
                   unsigned char* dstRgba, int dstW, int dstH)
{
    return GlScaleRgba(srcRgba, srcW, srcH, dstRgba, dstW, dstH);
}

void GlAnime4KResetConfig()
{
    Anime4KPipeline::ResetConfig();
}
