#ifndef GL_GPU_TIMER_H

// INTERNAL: library-internal, not part of the public API.
#define GL_GPU_TIMER_H

#include "perfstat.h"

/**
 * GPU segment timer using GL_TIME_ELAPSED queries (GL 3.3+), with a
 * wall-clock fallback when timer queries are unavailable.
 *
 * Usage (segments must be sequential — only one TIME_ELAPSED query may be
 * active at a time per context):
 *
 *   GlGpuTimer t;
 *   t.Begin();
 *   ... GL work ...
 *   t.End();
 *   ... GPU sync (e.g. glReadPixels) ...
 *   double ms;
 *   if (t.GetMs(ms)) { ... }
 *
 * GetMs() is only valid once the GPU has finished the segment; before that
 * it returns false instead of stalling on the query result.
 */
class GlGpuTimer {
public:
    GlGpuTimer() = default;
    ~GlGpuTimer();

    GlGpuTimer(const GlGpuTimer&) = delete;
    GlGpuTimer& operator=(const GlGpuTimer&) = delete;

    /** Start the segment. No-op if already active. */
    void Begin();

    /** End the segment (no-op if not active). */
    void End();

    /**
     * Fetch the segment duration in milliseconds. Returns false when the
     * result is not ready yet (GPU still running) or the timer was never
     * used. Wall-clock fallback is always ready after End().
     */
    bool GetMs(double& ms) const;

    /**
     * Like GetMs(), but blocks on the GL query result if it is not ready
     * yet. Only call after a GPU synchronization point (e.g. glReadPixels)
     * where the wait is effectively zero. Wall-clock timers never block.
     */
    bool GetMsWait(double& ms) const;

    /**
     * Trace-clock timestamp (µs) captured at Begin(); -1 if tracing was
     * not active. Used to place the segment in the trace: positioning from
     * the start keeps the slice inside its parent even when the GPU lags
     * behind the CPU.
     */
    long long BeginTraceUs() const { return beginTraceUs_; }

    /** True when backed by a GL timer query rather than wall clock. */
    bool IsGpuBacked() const { return useGpu_; }

private:
    bool active_ = false;
    bool useGpu_ = false;
    unsigned query_ = 0;
    long long wallStartUs_ = 0;
    long long wallEndUs_ = 0;
    long long beginTraceUs_ = -1;
};

/**
 * Publish a finished segment to the perf statistics and the Perfetto trace.
 * No-op when the timer never ran or profiling is off.
 *
 * Waits on the GL query result, so only call at a synchronization point
 * (all current call sites run after glReadPixels / async readback).
 */
inline void ReportGpuTimer(const char* name, const GlGpuTimer& timer) {
    double ms = 0.0;
    if (!timer.GetMsWait(ms)) return;
    ImageUtils::PerfRecord(name, ms);
    const long long beginUs = timer.BeginTraceUs();
    if (beginUs >= 0) {
        // Place the slice as [begin, begin + gpuDuration].
        ImageUtils::PerfTraceXAt(name, ms, beginUs + static_cast<long long>(ms * 1000.0));
    }
}

#endif // GL_GPU_TIMER_H
