#include "perfstat.h"
#include "log.h"

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/types.h>
#include <unistd.h>
#endif

#ifndef LOG_TAG
#define LOG_TAG "PERF"
#endif

namespace ImageUtils
{

using Clock = std::chrono::steady_clock;

namespace {

std::mutex g_mutex;
std::atomic<bool> g_enabled{false};
std::unordered_map<std::string, PerfStat> g_stats;

// ---- sample (event) history ----
const size_t kMaxEvents = 4096;
std::deque<PerfEvent> g_events;
uint64_t g_eventSeq = 0;

long long SystemNowUs() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

// Caller must hold g_mutex.
void UpdateStatsLocked(const char* name, double ms) {
    PerfStat& s = g_stats[name];
    if (s.count == 0) {
        s.minMs = ms;
        s.maxMs = ms;
    } else {
        if (ms < s.minMs) s.minMs = ms;
        if (ms > s.maxMs) s.maxMs = ms;
    }
    s.count++;
    s.lastMs = ms;
    s.totalMs += ms;
}

// Caller must hold g_mutex.
void AppendEventLocked(const char* name, long long startUs, long long endUs) {
    if (g_events.size() >= kMaxEvents)
        g_events.pop_front();
    PerfEvent e{};
    e.index = ++g_eventSeq;
    snprintf(e.name, sizeof(e.name), "%s", name);
    e.startUs = startUs;
    e.endUs = endUs;
    g_events.push_back(e);
}

// ---- trace state ----
FILE* g_traceFile = nullptr;
std::atomic<bool> g_traceActive{false};
std::mutex g_traceMutex;
Clock::time_point g_traceBase;
bool g_traceFirstEvent = true;
bool g_atexitRegistered = false;

long long TraceNowUsLocked() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               Clock::now() - g_traceBase)
        .count();
}

long long CurrentPid() {
#ifdef _WIN32
    return static_cast<long long>(GetCurrentProcessId());
#else
    return static_cast<long long>(getpid());
#endif
}

// Stable nonzero id per thread (0 is avoided: the Perfetto JSON parser
// misbehaves with pid/tid 0).
long long CurrentTid() {
    static thread_local long long tid = 0;
    if (tid == 0) {
        static std::atomic<long long> s_next{1};
        tid = s_next.fetch_add(1);
    }
    return tid;
}

void JsonEscape(const char* s, char* out, size_t outSize) {
    size_t o = 0;
    for (size_t i = 0; s[i] != '\0' && o + 2 < outSize; ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '"' || c == '\\') {
            out[o++] = '\\';
            out[o++] = static_cast<char>(c);
        } else if (c < 0x20) {
            // drop control characters
        } else {
            out[o++] = static_cast<char>(c);
        }
    }
    out[o] = '\0';
}

void WriteSepLocked() {
    if (g_traceFirstEvent) {
        fputc('\n', g_traceFile);
        g_traceFirstEvent = false;
    } else {
        fputs(",\n", g_traceFile);
    }
}

// Caller must hold g_traceMutex and have verified g_traceFile != nullptr.
void PerfTraceXAtLocked(const char* name, double ms, long long endUs) {
    long long durUs = static_cast<long long>(ms * 1000.0);
    long long tsUs = endUs - durUs;
    if (tsUs < 0) tsUs = 0;
    char esc[128];
    JsonEscape(name, esc, sizeof(esc));
    WriteSepLocked();
    fprintf(g_traceFile,
            "{\"name\":\"%s\",\"ph\":\"X\",\"pid\":%lld,\"tid\":%lld,"
            "\"ts\":%lld,\"dur\":%lld}",
            esc, CurrentPid(), CurrentTid(), tsUs, durUs);
}

// Per-thread open B/E stack so End() pairs the innermost begin.
std::vector<const char*>& BeginStack() {
    static thread_local std::vector<const char*> stack;
    return stack;
}

void AtexitStop() { PerfTraceStop(); }

double EpochMs(Clock::time_point tp) {
    return std::chrono::duration<double, std::milli>(tp.time_since_epoch())
        .count();
}

} // namespace

/* ------------------------------ statistics ------------------------------ */

void PerfSetEnabled(int on) { g_enabled.store(on != 0); }

int PerfIsEnabled(void) { return g_enabled.load() ? 1 : 0; }

int PerfAnyActive(void) {
    return (g_enabled.load() || g_traceActive.load()) ? 1 : 0;
}

void PerfRecord(const char* name, double ms) {
    if (name == nullptr) return;
    if (!g_enabled.load() && !g_traceActive.load()) return;
    long long endUs = SystemNowUs();
    long long startUs = endUs - static_cast<long long>(ms * 1000.0);
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_enabled.load())
        UpdateStatsLocked(name, ms);
    AppendEventLocked(name, startUs, endUs);
}

const PerfStat* PerfQuery(const char* name) {
    if (name == nullptr) return nullptr;
    std::lock_guard<std::mutex> lock(g_mutex);
    auto it = g_stats.find(name);
    return it == g_stats.end() ? nullptr : &it->second;
}

int PerfGetStats(PerfStatItem* items, int max) {
    if (items == nullptr || max <= 0) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    int n = 0;
    for (const auto& kv : g_stats) {
        if (n >= max) break;
        snprintf(items[n].name, sizeof(items[n].name), "%s", kv.first.c_str());
        items[n].stat = kv.second;
        ++n;
    }
    return n;
}

void PerfReset(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_stats.clear();
    g_events.clear();
    g_eventSeq = 0;
}

int PerfGetEvents(PerfEvent* out, int max) {
    if (out == nullptr || max <= 0) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    int n = static_cast<int>(g_events.size());
    if (n > max) n = max;
    int start = static_cast<int>(g_events.size()) - n;
    for (int i = 0; i < n; ++i)
        out[i] = g_events[start + i];
    return n;
}

int PerfEventCount(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return static_cast<int>(g_events.size());
}

void PerfClearEvents(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_events.clear();
    g_eventSeq = 0;
}

void PerfReport(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_stats.empty()) {
        printf("perf stats: no samples\n");
        return;
    }
    printf("%-20s %8s %10s %10s %10s %10s\n",
           "slot", "count", "last(ms)", "avg(ms)", "min(ms)", "max(ms)");
    for (const auto& kv : g_stats) {
        const PerfStat& s = kv.second;
        double avg = s.count ? s.totalMs / static_cast<double>(s.count) : 0.0;
        printf("%-20s %8llu %10.3f %10.3f %10.3f %10.3f\n",
               kv.first.c_str(), static_cast<unsigned long long>(s.count),
               s.lastMs, avg, s.minMs, s.maxMs);
    }
}

/* -------------------------- Chrome JSON trace -------------------------- */

int PerfTraceStart(const char* path) {
    if (path == nullptr || path[0] == '\0') return -1;
    std::lock_guard<std::mutex> lock(g_traceMutex);
    if (g_traceFile != nullptr) {
        fputs("\n]}\n", g_traceFile);
        fclose(g_traceFile);
        g_traceFile = nullptr;
    }
    FILE* f = fopen(path, "wb");
    if (f == nullptr) {
        LOGE("perf trace: cannot open %s", path);
        return -1;
    }
    g_traceFile = f;
    g_traceActive.store(true);
    g_traceBase = Clock::now();
    g_traceFirstEvent = true;
    fputs("{\"traceEvents\":[", f);
    if (!g_atexitRegistered) {
        atexit(AtexitStop);
        g_atexitRegistered = true;
    }
    // Process metadata so Perfetto shows a meaningful name.
    char esc[128];
    JsonEscape("ImageViewer", esc, sizeof(esc));
    fprintf(f,
            "\n{\"name\":\"process_name\",\"ph\":\"M\",\"pid\":%lld,"
            "\"args\":{\"name\":\"%s\"}}",
            CurrentPid(), esc);
    g_traceFirstEvent = false;
    LOGI("perf trace: recording to %s", path);
    return 0;
}

void PerfTraceStop(void) {
    std::lock_guard<std::mutex> lock(g_traceMutex);
    if (g_traceFile == nullptr) return;
    // Close any B/E left open by this thread so the JSON stays valid.
    std::vector<const char*>& stack = BeginStack();
    while (!stack.empty()) {
        WriteSepLocked();
        char esc[128];
        JsonEscape(stack.back(), esc, sizeof(esc));
        fprintf(g_traceFile,
                "{\"name\":\"%s\",\"ph\":\"E\",\"pid\":%lld,\"tid\":%lld,"
                "\"ts\":%lld}",
                esc, CurrentPid(), CurrentTid(), TraceNowUsLocked());
        stack.pop_back();
    }
    fputs("\n]}\n", g_traceFile);
    fclose(g_traceFile);
    g_traceFile = nullptr;
    g_traceActive.store(false);
    LOGI("perf trace: stopped");
}

int PerfTraceIsActive(void) { return g_traceActive.load() ? 1 : 0; }

long long PerfTraceNowUs(void) {
    if (!g_traceActive.load()) return -1;
    std::lock_guard<std::mutex> lock(g_traceMutex);
    if (g_traceFile == nullptr) return -1;
    return TraceNowUsLocked();
}

void PerfTraceX(const char* name, double ms) {
    if (name == nullptr || !g_traceActive.load()) return;
    std::lock_guard<std::mutex> lock(g_traceMutex);
    if (g_traceFile == nullptr) return;
    PerfTraceXAtLocked(name, ms, TraceNowUsLocked());
}

void PerfTraceXAt(const char* name, double ms, long long endUs) {
    if (name == nullptr || endUs < 0 || !g_traceActive.load()) return;
    std::lock_guard<std::mutex> lock(g_traceMutex);
    if (g_traceFile == nullptr) return;
    PerfTraceXAtLocked(name, ms, endUs);
}

void PerfTraceBegin(const char* name) {
    if (name == nullptr || !g_traceActive.load()) return;
    std::lock_guard<std::mutex> lock(g_traceMutex);
    if (g_traceFile == nullptr) return;
    BeginStack().push_back(name);
    char esc[128];
    JsonEscape(name, esc, sizeof(esc));
    WriteSepLocked();
    fprintf(g_traceFile,
            "{\"name\":\"%s\",\"ph\":\"B\",\"pid\":%lld,\"tid\":%lld,"
            "\"ts\":%lld}",
            esc, CurrentPid(), CurrentTid(), TraceNowUsLocked());
}

void PerfTraceEnd(void) {
    if (!g_traceActive.load()) return;
    std::vector<const char*>& stack = BeginStack();
    if (stack.empty()) return;
    const char* name = stack.back();
    std::lock_guard<std::mutex> lock(g_traceMutex);
    if (g_traceFile == nullptr) {
        stack.pop_back();
        return;
    }
    stack.pop_back();
    char esc[128];
    JsonEscape(name, esc, sizeof(esc));
    WriteSepLocked();
    fprintf(g_traceFile,
            "{\"name\":\"%s\",\"ph\":\"E\",\"pid\":%lld,\"tid\":%lld,"
            "\"ts\":%lld}",
            esc, CurrentPid(), CurrentTid(), TraceNowUsLocked());
}

void PerfTraceInstant(const char* name) {
    if (name == nullptr || !g_traceActive.load()) return;
    std::lock_guard<std::mutex> lock(g_traceMutex);
    if (g_traceFile == nullptr) return;
    char esc[128];
    JsonEscape(name, esc, sizeof(esc));
    WriteSepLocked();
    fprintf(g_traceFile,
            "{\"name\":\"%s\",\"ph\":\"I\",\"pid\":%lld,\"tid\":%lld,"
            "\"ts\":%lld,\"s\":\"t\"}",
            esc, CurrentPid(), CurrentTid(), TraceNowUsLocked());
}

int PerfInitFromEnv(void) {
    int configured = 0;
    const char* stat = getenv("PERF_STAT");
    if (stat != nullptr && stat[0] != '\0' && strcmp(stat, "0") != 0) {
        PerfSetEnabled(1);
        configured = 1;
    }
    const char* trace = getenv("PERF_TRACE");
    if (trace != nullptr && trace[0] != '\0' && strcmp(trace, "0") != 0) {
        const char* path = (strcmp(trace, "1") == 0) ? "perf_trace.json" : trace;
        if (PerfTraceStart(path) == 0) configured = 1;
    }
    return configured;
}

/* -------------------------------- timer -------------------------------- */

ScopedTimer::ScopedTimer(const char* name)
    : name_(name), startUs_(-1), wallStartUs_(-1), record_(false),
      event_(false), startMs_(0.0) {
    bool statsActive = PerfIsEnabled() != 0;
    bool traceActive = PerfTraceIsActive() != 0;
    if (!statsActive && !traceActive) return;
    Clock::time_point now = Clock::now();
    event_ = true;
    wallStartUs_ = SystemNowUs();
    if (statsActive) {
        record_ = true;
        startMs_ = EpochMs(now);
    }
    if (traceActive) {
        std::lock_guard<std::mutex> lock(g_traceMutex);
        if (g_traceFile != nullptr) {
            startUs_ = std::chrono::duration_cast<std::chrono::microseconds>(
                           now - g_traceBase)
                           .count();
        }
    }
}

ScopedTimer::~ScopedTimer() {
    Clock::time_point now = Clock::now();
    if (event_) {
        long long endUs = SystemNowUs();
        std::lock_guard<std::mutex> lock(g_mutex);
        if (record_)
            UpdateStatsLocked(name_, EpochMs(now) - startMs_);
        AppendEventLocked(name_, wallStartUs_, endUs);
    }
    if (startUs_ >= 0) {
        std::lock_guard<std::mutex> lock(g_traceMutex);
        if (g_traceFile != nullptr) {
            long long endUs = TraceNowUsLocked();
            long long tsUs = startUs_;
            long long durUs = endUs - startUs_;
            if (durUs < 0) durUs = 0;
            char esc[128];
            JsonEscape(name_, esc, sizeof(esc));
            WriteSepLocked();
            fprintf(g_traceFile,
                    "{\"name\":\"%s\",\"ph\":\"X\",\"pid\":%lld,\"tid\":%lld,"
                    "\"ts\":%lld,\"dur\":%lld}",
                    esc, CurrentPid(), CurrentTid(), tsUs, durUs);
        }
    }
}

} // namespace ImageUtils
