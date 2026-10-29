#ifndef PERFSTAT_H
#define PERFSTAT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Aggregated timing statistics for one named slot.
 * All times are in milliseconds.
 */
typedef struct PerfStat {
    uint64_t count;
    double lastMs;
    double totalMs;
    double minMs;
    double maxMs;
} PerfStat;

/** One entry returned by PerfGetStats(). */
typedef struct PerfStatItem {
    char name[64];
    PerfStat stat;
} PerfStatItem;

/** Enable/disable statistics collection. Default: disabled (zero overhead). */
void PerfSetEnabled(int on);
int PerfIsEnabled(void);

/** 1 when either statistics collection or trace recording is active. */
int PerfAnyActive(void);

/** Record one sample (ms) into the named slot. No-op when disabled. */
void PerfRecord(const char* name, double ms);

/** Query one slot. Returns NULL if the slot does not exist. */
const PerfStat* PerfQuery(const char* name);

/** Snapshot all slots into @p items (up to @p max). Returns number copied. */
int PerfGetStats(PerfStatItem* items, int max);

/** Reset all statistics. */
void PerfReset(void);

/** Log the full statistics table via LOGI. */
void PerfReport(void);

/* ---------------- Perfetto / Chrome JSON trace output ---------------- */

#ifdef __cplusplus
} // extern "C"

/**
 * RAII timer: records elapsed wall time of the scope into the named slot
 * (when statistics are enabled) and emits a complete ("X") event into the
 * Perfetto/Chrome JSON trace (when a trace is recording).
 */
class ScopedTimer {
public:
    explicit ScopedTimer(const char* name);
    ~ScopedTimer();

    ScopedTimer(const ScopedTimer&) = delete;
    ScopedTimer& operator=(const ScopedTimer&) = delete;

private:
    const char* name_;
    long long startUs_;   // trace clock origin, -1 when trace inactive
    bool record_;         // statistics active at construction
    double startMs_;
};

extern "C" {
#endif

/**
 * Start recording a Chrome Trace Event JSON file (openable in
 * ui.perfetto.dev). Returns 0 on success, -1 on failure.
 * Safe to call when already recording (restarts the file).
 */
int PerfTraceStart(const char* path);

/** Finish and close the trace file. No-op when not recording. */
void PerfTraceStop(void);

/** 1 while a trace is being recorded. */
int PerfTraceIsActive(void);

/** Current trace timestamp in microseconds since PerfTraceStart(). */
long long PerfTraceNowUs(void);

/** Emit a complete ("X") event spanning @p ms ending now. */
void PerfTraceX(const char* name, double ms);

/**
 * Emit a complete ("X") event spanning @p ms ending at @p endUs
 * (trace-clock microseconds). Used when a result (e.g. a GL timer query)
 * becomes available after the fact.
 */
void PerfTraceXAt(const char* name, double ms, long long endUs);

/** Emit a begin ("B") event. Events on one thread must nest. */
void PerfTraceBegin(const char* name);

/** Emit an end ("E") event pairing the innermost open begin. */
void PerfTraceEnd(void);

/** Emit an instant ("I") event. */
void PerfTraceInstant(const char* name);

/**
 * Read environment variables and apply configuration:
 *   PERF_STAT=1          -> PerfSetEnabled(1)
 *   PERF_TRACE=<path>    -> PerfTraceStart(path) ("1" uses perf_trace.json)
 * Returns 0 when nothing was configured.
 */
int PerfInitFromEnv(void);

#ifdef __cplusplus
}
#endif

#endif // PERFSTAT_H
