#include "test.h"
#include "perfstat.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

using namespace ImageUtils;

// ============================================================================
// Unit tests for ImageViewLib/utils/perfstat:
//   - statistics aggregation (count/last/min/max/avg, enable gating)
//   - ScopedTimer recording
//   - Chrome Trace Event JSON output (Perfetto compatible)
// ============================================================================

namespace
{

std::string ReadFileAll(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

int CountOccurrences(const std::string& haystack, const std::string& needle)
{
    int n = 0;
    size_t pos = 0;
    while ((pos = haystack.find(needle, pos)) != std::string::npos)
    {
        ++n;
        pos += needle.size();
    }
    return n;
}

// Minimal structural validation of a Chrome Trace JSON file.
void ValidateTraceJson(const std::string& json)
{
    ASSERT_FALSE(json.empty());
    ASSERT_NE(std::string::npos, json.find("{\"traceEvents\":["));
    ASSERT_NE(std::string::npos, json.rfind("]}"));

    // Balanced braces / brackets (ignoring content inside strings).
    int brace = 0, bracket = 0;
    bool inStr = false, esc = false;
    for (char c : json)
    {
        if (inStr)
        {
            if (esc) esc = false;
            else if (c == '\\') esc = true;
            else if (c == '"') inStr = false;
            continue;
        }
        if (c == '"') inStr = true;
        else if (c == '{') ++brace;
        else if (c == '}') --brace;
        else if (c == '[') ++bracket;
        else if (c == ']') --bracket;
        ASSERT_GE(brace, 0);
        ASSERT_GE(bracket, 0);
    }
    EXPECT_EQ(0, brace);
    EXPECT_EQ(0, bracket);
}

} // namespace

// ----------------------------------------------------------------------------
// Statistics aggregation
// ----------------------------------------------------------------------------

TEST(PerfStat, RecordAndAggregate)
{
    PerfReset();
    PerfSetEnabled(1);

    PerfRecord("unit.slot", 10.0);
    PerfRecord("unit.slot", 20.0);
    PerfRecord("unit.slot", 5.0);

    const PerfStat* s = PerfQuery("unit.slot");
    ASSERT_NE(nullptr, s);
    EXPECT_EQ(3u, s->count);
    EXPECT_DOUBLE_EQ(5.0, s->minMs);
    EXPECT_DOUBLE_EQ(20.0, s->maxMs);
    EXPECT_DOUBLE_EQ(5.0, s->lastMs);
    EXPECT_DOUBLE_EQ(35.0, s->totalMs);

    PerfSetEnabled(0);
}

TEST(PerfStat, DisabledIsNoop)
{
    PerfReset();
    PerfSetEnabled(0);

    PerfRecord("unit.disabled", 1.0);
    EXPECT_EQ(nullptr, PerfQuery("unit.disabled"));

    PerfSetEnabled(1);
}

TEST(PerfStat, ResetClears)
{
    PerfReset();
    PerfSetEnabled(1);
    PerfRecord("unit.reset", 1.0);
    ASSERT_NE(nullptr, PerfQuery("unit.reset"));

    PerfReset();
    EXPECT_EQ(nullptr, PerfQuery("unit.reset"));
    PerfSetEnabled(0);
}

TEST(PerfStat, Snapshot)
{
    PerfReset();
    PerfSetEnabled(1);
    PerfRecord("unit.a", 1.0);
    PerfRecord("unit.b", 2.0);
    PerfRecord("unit.c", 3.0);

    PerfStatItem items[8];
    int n = PerfGetStats(items, 8);
    EXPECT_EQ(3, n);

    PerfStatItem one[1];
    EXPECT_EQ(1, PerfGetStats(one, 1));

    EXPECT_EQ(0, PerfGetStats(nullptr, 8));
    EXPECT_EQ(0, PerfGetStats(one, 0));
    PerfSetEnabled(0);
}

// ----------------------------------------------------------------------------
// ScopedTimer
// ----------------------------------------------------------------------------

TEST(PerfStat, ScopedTimerRecords)
{
    PerfReset();
    PerfSetEnabled(1);
    {
        ScopedTimer t("unit.scoped");
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    const PerfStat* s = PerfQuery("unit.scoped");
    ASSERT_NE(nullptr, s);
    EXPECT_EQ(1u, s->count);
    EXPECT_GE(s->lastMs, 4.0);
    EXPECT_LE(s->lastMs, 1000.0);
    PerfSetEnabled(0);
}

TEST(PerfStat, ScopedTimerNoopWhenDisabled)
{
    PerfReset();
    PerfSetEnabled(0);
    {
        ScopedTimer t("unit.scoped.off");
    }
    EXPECT_EQ(nullptr, PerfQuery("unit.scoped.off"));
}

// ----------------------------------------------------------------------------
// Event history
// ----------------------------------------------------------------------------

TEST(PerfEvent, RecordAndSnapshot)
{
    PerfReset();
    PerfSetEnabled(1);
    PerfRecord("event.a", 1.5);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    PerfRecord("event.b", 2.5);

    EXPECT_EQ(2, PerfEventCount());

    PerfEvent events[8];
    int n = PerfGetEvents(events, 8);
    ASSERT_EQ(2, n);
    EXPECT_EQ(1u, events[0].index);
    EXPECT_EQ(2u, events[1].index);
    EXPECT_STREQ("event.a", events[0].name);
    EXPECT_STREQ("event.b", events[1].name);
    EXPECT_LE(events[0].startUs, events[0].endUs);
    EXPECT_LE(events[1].startUs, events[1].endUs);
    EXPECT_LE(events[0].endUs, events[1].endUs);
    EXPECT_LE(events[0].endUs - events[0].startUs, 1000000LL);
    PerfSetEnabled(0);
}

TEST(PerfEvent, LatestWindowAndBounds)
{
    PerfReset();
    PerfSetEnabled(1);
    for (int i = 0; i < 5; ++i)
        PerfRecord("event.n", 1.0);

    PerfEvent two[2];
    int n = PerfGetEvents(two, 2);
    ASSERT_EQ(2, n);
    EXPECT_EQ(4u, two[0].index);
    EXPECT_EQ(5u, two[1].index);

    EXPECT_EQ(0, PerfGetEvents(nullptr, 2));
    EXPECT_EQ(0, PerfGetEvents(two, 0));
    PerfSetEnabled(0);
}

TEST(PerfEvent, TraceOnlyStillRecords)
{
    PerfReset();
    PerfSetEnabled(0);
    const char* path = "perf_event_trace_only.json";
    ASSERT_EQ(0, PerfTraceStart(path));
    {
        ScopedTimer t("event.trace.only");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    PerfTraceStop();
    remove(path);

    EXPECT_EQ(nullptr, PerfQuery("event.trace.only"));
    EXPECT_EQ(1, PerfEventCount());
    PerfEvent e[1];
    ASSERT_EQ(1, PerfGetEvents(e, 1));
    EXPECT_STREQ("event.trace.only", e[0].name);
    EXPECT_GE(e[0].endUs - e[0].startUs, 1000LL);
}

TEST(PerfEvent, DisabledDoesNotRecord)
{
    PerfReset();
    PerfSetEnabled(0);
    PerfRecord("event.off", 1.0);
    EXPECT_EQ(0, PerfEventCount());
}

TEST(PerfEvent, ClearAndReset)
{
    PerfReset();
    PerfSetEnabled(1);
    PerfRecord("event.r", 1.0);
    PerfRecord("event.r", 1.0);
    EXPECT_EQ(2, PerfEventCount());

    PerfClearEvents();
    EXPECT_EQ(0, PerfEventCount());

    PerfRecord("event.r", 1.0);
    PerfEvent e[2];
    ASSERT_EQ(1, PerfGetEvents(e, 2));
    EXPECT_EQ(1u, e[0].index);

    PerfReset();
    EXPECT_EQ(0, PerfEventCount());
    PerfSetEnabled(0);
}

// ----------------------------------------------------------------------------
// Chrome JSON trace output
// ----------------------------------------------------------------------------

TEST(PerfTrace, StartRecordStop)
{
    const char* path = "perf_test_trace.json";
    PerfReset();
    ASSERT_EQ(0, PerfTraceStart(path));
    ASSERT_EQ(1, PerfTraceIsActive());
    EXPECT_GE(PerfTraceNowUs(), 0);

    PerfTraceBegin("outer");
    PerfTraceBegin("inner");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    PerfTraceEnd();
    PerfTraceEnd();

    {
        ScopedTimer t("unit.trace.x");
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    PerfTraceInstant("unit.instant");

    PerfTraceStop();
    EXPECT_EQ(0, PerfTraceIsActive());

    std::string json = ReadFileAll(path);
    ValidateTraceJson(json);
    EXPECT_NE(std::string::npos, json.find("\"name\":\"outer\""));
    EXPECT_NE(std::string::npos, json.find("\"ph\":\"B\""));
    EXPECT_NE(std::string::npos, json.find("\"ph\":\"E\""));
    EXPECT_NE(std::string::npos, json.find("\"name\":\"unit.trace.x\""));
    EXPECT_NE(std::string::npos, json.find("\"ph\":\"X\""));
    EXPECT_NE(std::string::npos, json.find("\"name\":\"unit.instant\""));
    EXPECT_NE(std::string::npos, json.find("\"ph\":\"I\""));
    EXPECT_NE(std::string::npos, json.find("\"process_name\""));

    // B events must precede their matching E events.
    size_t bOuter = json.find("\"name\":\"outer\",\"ph\":\"B\"");
    size_t eOuter = json.find("\"name\":\"outer\",\"ph\":\"E\"");
    ASSERT_NE(std::string::npos, bOuter);
    ASSERT_NE(std::string::npos, eOuter);
    EXPECT_LT(bOuter, eOuter);

    // Nonzero pid/tid (Perfetto parser breaks on 0).
    EXPECT_NE(std::string::npos, json.find("\"pid\":"));
    EXPECT_NE(std::string::npos, json.find("\"tid\":"));

    remove(path);
}

TEST(PerfTrace, StopWhenNotRecordingIsNoop)
{
    PerfTraceStop();
    EXPECT_EQ(0, PerfTraceIsActive());
    PerfTraceX("nothing", 1.0); // must not crash
    PerfTraceBegin("nothing");
    PerfTraceEnd();
}

TEST(PerfTrace, InvalidPathFails)
{
    EXPECT_EQ(-1, PerfTraceStart(nullptr));
    EXPECT_EQ(-1, PerfTraceStart(""));
    EXPECT_EQ(-1, PerfTraceStart("no_such_dir_xyz/trace.json"));
    EXPECT_EQ(0, PerfTraceIsActive());
}
