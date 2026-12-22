#include "app_common.h"
#include "plugin_perf.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <set>
#include <thread>

namespace Application
{
    // ---- Plugin performance (IVP_OP_QUERY_PERF) ----
    // Plugin timers are read through an ordinary invoke, so a query shares the
    // sandbox's call serialization with real work. Polling therefore runs on a
    // background thread and the window only reads a cache: a two second super
    // resolution job must not freeze the UI, and the UI must not queue a query
    // behind that job either.
    struct PluginPerfPanel
    {
        std::mutex mutex;
        std::map<std::string, Plugins::PluginPerfSnapshot> snapshots;
        std::map<std::string, std::string> errors;
        std::set<std::string> resetRequests;
        std::thread worker;
        std::atomic<bool> running{ false };

        void Start()
        {
            if (running.exchange(true))
                return;
            worker = std::thread([this]() { Loop(); });
        }

        void Stop()
        {
            if (!running.exchange(false))
                return;
            if (worker.joinable())
                worker.join();
        }

        void RequestReset(const std::string& id)
        {
            std::lock_guard<std::mutex> lock(mutex);
            resetRequests.insert(id);
        }

        // Copies the cached snapshot. Returns false when nothing has parsed yet
        // and reports why the last poll failed, if it did.
        bool Copy(const std::string& id, Plugins::PluginPerfSnapshot& snapshot,
            std::string& error)
        {
            std::lock_guard<std::mutex> lock(mutex);
            const auto failure = errors.find(id);
            if (failure != errors.end())
                error = failure->second;
            const auto it = snapshots.find(id);
            if (it == snapshots.end() || !it->second.Valid())
                return false;
            snapshot = it->second;
            error.clear();
            return true;
        }

        void Poll()
        {
            const std::vector<Plugins::PluginInfo> infos =
                Plugins::GetPluginRegistry().Snapshot();
            for (const Plugins::PluginInfo& info : infos)
            {
                // Only a live host is polled: EnsureHost on an unavailable
                // plugin would spawn a sandbox from a background timer.
                if (!info.hasPerfQuery || !info.available)
                    continue;

                bool reset = false;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    const auto it = resetRequests.find(info.id);
                    if (it != resetRequests.end())
                    {
                        reset = true;
                        resetRequests.erase(it);
                    }
                }

                Plugins::PerfQueryOptions options;
                options.reset = reset;
                Plugins::PluginPerfSnapshot snapshot;
                std::string error;
                if (Plugins::GetImagePluginClient().QueryPerf(options, snapshot,
                        error, info.id))
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    snapshots[info.id] = snapshot;
                    errors.erase(info.id);
                }
                else
                {
                    // Keep the last good snapshot: a busy or reloading plugin
                    // must not blank the table.
                    std::lock_guard<std::mutex> lock(mutex);
                    errors[info.id] = error;
                }
            }
        }

    private:
        void Loop()
        {
            while (running.load())
            {
                Poll();
                for (int i = 0; i < 10 && running.load(); ++i)
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
    };

    static PluginPerfPanel g_pluginPerfPanel;

    // One section inside the perf window: per plugin, the aggregates the plugin
    // reported plus a timeline of its most recent calls.
    void RenderPluginPerfSection()
    {
        g_pluginPerfPanel.Start();

        const std::vector<Plugins::PluginInfo> infos =
            Plugins::GetPluginRegistry().Snapshot();
        bool sawLive = false;
        bool sawReported = false;
        for (const Plugins::PluginInfo& info : infos)
        {
            if (!info.available)
                continue;
            sawLive = true;

            ImGui::PushID(info.id.c_str());
            ImGui::Text("%s %s (pid %u)",
                info.name.empty() ? info.id.c_str() : info.name.c_str(),
                info.version.c_str(), info.childPid);
            if (!info.hasPerfQuery)
            {
                ImGui::TextDisabled("%s",
                    _T("This plugin does not report performance"));
                ImGui::PopID();
                ImGui::Separator();
                continue;
            }
            sawReported = true;

            ImGui::SameLine();
            if (ImGui::SmallButton(_T("Reset")))
                g_pluginPerfPanel.RequestReset(info.id);

            Plugins::PluginPerfSnapshot snapshot;
            std::string error;
            if (!g_pluginPerfPanel.Copy(info.id, snapshot, error))
            {
                ImGui::TextDisabled("%s", error.empty()
                    ? _T("no snapshot yet") : error.c_str());
                ImGui::PopID();
                ImGui::Separator();
                continue;
            }

            if (ImGui::BeginTable("pluginPerf", 7,
                    ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                    ImGuiTableFlags_ScrollY, ImVec2(0, 0)))
            {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn(_T("Op"),
                    ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn(_T("Count"),
                    ImGuiTableColumnFlags_WidthFixed, 70.0f);
                ImGui::TableSetupColumn(_T("Avg (ms)"),
                    ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn(_T("Min (ms)"),
                    ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn(_T("Max (ms)"),
                    ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn(_T("GPU (ms)"),
                    ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn(_T("Failed"),
                    ImGuiTableColumnFlags_WidthFixed, 60.0f);
                ImGui::TableHeadersRow();
                for (const Plugins::PluginPerfOp& op : snapshot.ops)
                {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    if (op.name.empty())
                    {
                        char opcodeText[32];
                        snprintf(opcodeText, sizeof(opcodeText), "op %u",
                            op.opcode);
                        ImGui::TextUnformatted(opcodeText);
                    }
                    else
                    {
                        ImGui::TextUnformatted(op.name.c_str());
                    }
                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%llu", (unsigned long long)op.count);
                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%.2f", op.AverageUs() / 1000.0);
                    ImGui::TableSetColumnIndex(3);
                    ImGui::Text("%.2f", op.minUs / 1000.0);
                    ImGui::TableSetColumnIndex(4);
                    ImGui::Text("%.2f", op.maxUs / 1000.0);
                    ImGui::TableSetColumnIndex(5);
                    if (snapshot.gpuTiming && op.gpuTotalUs > 0.0)
                        ImGui::Text("%.2f",
                            op.gpuTotalUs / 1000.0 / static_cast<double>(
                                op.count != 0 ? op.count : 1));
                    else
                        ImGui::TextDisabled("-");
                    ImGui::TableSetColumnIndex(6);
                    ImGui::Text("%llu", (unsigned long long)op.failures);
                }
                if (snapshot.ops.empty())
                {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextDisabled(_T("no calls recorded yet"));
                }
                ImGui::EndTable();
            }

            // Timeline of the retained calls, oldest to newest. Plugin clocks
            // are not the host's, so the x axis is "sample order", not wall
            // time: only the durations are comparable across processes.
            if (!snapshot.samples.empty())
            {
                std::vector<float> timeline;
                const size_t first = snapshot.samples.size() > 120
                    ? snapshot.samples.size() - 120 : 0;
                float peak = 0.0f;
                for (size_t i = first; i < snapshot.samples.size(); ++i)
                {
                    const float ms = static_cast<float>(
                        snapshot.samples[i].durationUs) / 1000.0f;
                    timeline.push_back(ms);
                    if (ms > peak)
                        peak = ms;
                }
                char overlay[64];
                snprintf(overlay, sizeof(overlay), "%zu samples, peak %.1f ms",
                    timeline.size(), peak);
                ImGui::PlotLines("##pluginPerfTimeline", timeline.data(),
                    static_cast<int>(timeline.size()), 0, overlay, 0.0f,
                    peak > 0.0f ? peak * 1.1f : 1.0f, ImVec2(0, 60));
            }

            if (snapshot.truncated)
                ImGui::TextDisabled("%s", _T("sample ring was truncated"));
            if (snapshot.droppedSamples != 0)
                ImGui::TextDisabled("%llu samples dropped",
                    (unsigned long long)snapshot.droppedSamples);

            ImGui::PopID();
            ImGui::Separator();
        }

        if (!sawLive)
            ImGui::TextDisabled("%s", _T("No plugin registered"));
        else if (!sawReported)
            ImGui::TextDisabled("%s",
                _T("This plugin does not report performance"));
    }

    void StopPluginPerfPanel()
    {
        g_pluginPerfPanel.Stop();
    }
}
