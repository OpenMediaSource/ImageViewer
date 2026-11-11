#include "glbackend.h"

#include <atomic>

namespace ImageGL
{

namespace
{
std::atomic<bool> g_gpuEnabled{true};
}

void SetGpuEnabled(bool enabled)
{
    g_gpuEnabled.store(enabled, std::memory_order_release);
}

bool GlGpuEnabled()
{
    return g_gpuEnabled.load(std::memory_order_acquire);
}

} // namespace ImageGL
