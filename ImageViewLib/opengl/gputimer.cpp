#include "gputimer.h"
#include "perfstat.h"

#include <glad/glad.h>

#include <chrono>

namespace {

using Clock = std::chrono::steady_clock;

long long WallUs(Clock::time_point tp) {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               tp.time_since_epoch())
        .count();
}

bool TimerQueriesSupported() {
    // glad leaves the function pointers null until a GL context is loaded.
    static const bool supported =
        (glad_glGenQueries != nullptr) &&
        (glad_glDeleteQueries != nullptr) &&
        (glad_glBeginQuery != nullptr) &&
        (glad_glEndQuery != nullptr) &&
        (glad_glGetQueryObjectuiv != nullptr) &&
        (glad_glGetQueryObjectui64v != nullptr);
    return supported;
}

} // namespace

GlGpuTimer::~GlGpuTimer() {
    End();
    if (query_ != 0 && glad_glDeleteQueries != nullptr) {
        glad_glDeleteQueries(1, &query_);
        query_ = 0;
    }
}

void GlGpuTimer::Begin() {
    if (active_ || !ImageUtils::PerfAnyActive()) return; // zero cost when profiling off
    active_ = true;
    beginTraceUs_ = ImageUtils::PerfTraceNowUs();
    if (TimerQueriesSupported()) {
        if (query_ == 0) {
            glad_glGenQueries(1, &query_);
        }
        if (query_ != 0) {
            glad_glBeginQuery(GL_TIME_ELAPSED, query_);
            useGpu_ = true;
            return;
        }
    }
    useGpu_ = false;
    wallStartUs_ = WallUs(Clock::now());
}

void GlGpuTimer::End() {
    if (!active_) return;
    active_ = false;
    if (useGpu_) {
        glad_glEndQuery(GL_TIME_ELAPSED);
    } else {
        wallEndUs_ = WallUs(Clock::now());
    }
}

bool GlGpuTimer::GetMs(double& ms) const {
    if (active_) return false; // segment still running
    if (useGpu_) {
        if (query_ == 0 || glad_glGetQueryObjectui64v == nullptr) return false;
        GLuint available = 0;
        glad_glGetQueryObjectuiv(query_, GL_QUERY_RESULT_AVAILABLE, &available);
        if (!available) return false; // GPU not finished yet — do not stall
        GLuint64 ns = 0;
        glad_glGetQueryObjectui64v(query_, GL_QUERY_RESULT, &ns);
        ms = static_cast<double>(ns) / 1.0e6;
        return true;
    }
    if (wallStartUs_ == 0 && wallEndUs_ == 0) return false; // never used
    ms = static_cast<double>(wallEndUs_ - wallStartUs_) / 1000.0;
    return true;
}

bool GlGpuTimer::GetMsWait(double& ms) const {
    if (active_) return false; // segment still running
    if (useGpu_) {
        if (query_ == 0 || glad_glGetQueryObjectui64v == nullptr) return false;
        // GL_QUERY_RESULT blocks until the GPU finishes the segment; call
        // sites are at synchronization points so this wait is ~zero.
        GLuint64 ns = 0;
        glad_glGetQueryObjectui64v(query_, GL_QUERY_RESULT, &ns);
        ms = static_cast<double>(ns) / 1.0e6;
        return true;
    }
    if (wallStartUs_ == 0 && wallEndUs_ == 0) return false; // never used
    ms = static_cast<double>(wallEndUs_ - wallStartUs_) / 1000.0;
    return true;
}
