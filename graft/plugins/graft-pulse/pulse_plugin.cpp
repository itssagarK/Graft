#include <graft/graft_plugin_cpp.h>
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <vector>
#include <string>
#include <psapi.h>

#pragma comment(lib, "pdh.lib")

using json = nlohmann::json;

class PulsePlugin : public graft::Plugin {
public:
    void on_init(graft::PluginContext& ctx) override {
        ctx_ = &ctx;
        
        // Initialize PDH Query
        if (PdhOpenQuery(NULL, NULL, &cpu_query_) == ERROR_SUCCESS) {
            PdhAddCounterW(cpu_query_, L"\\Processor(_Total)\\% Processor Time", NULL, &cpu_counter_);
            PdhCollectQueryData(cpu_query_);
        }
        
        ctx.log_info("Graft Pulse: High-Performance monitoring active.");
    }

    ::GraftValue on_call(const std::string& method, const json& args) override {
        if (method == "pulse.getRealtimeMetrics") {
            // 1. CPU Usage (via PDH)
            PDH_FMT_COUNTERVALUE counterVal;
            PdhCollectQueryData(cpu_query_);
            PdhGetFormattedCounterValue(cpu_counter_, PDH_FMT_DOUBLE, NULL, &counterVal);
            double cpu_total = counterVal.doubleValue;

            // 2. RAM Usage
            MEMORYSTATUSEX memInfo;
            memInfo.dwLength = sizeof(MEMORYSTATUSEX);
            GlobalMemoryStatusEx(&memInfo);

            // 3. Process Specifics
            PROCESS_MEMORY_COUNTERS_EX pmc;
            GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc));

            json stats = {
                {"cpu", {
                    {"total", cpu_total},
                    {"threads", std::thread::hardware_concurrency()}
                }},
                {"memory", {
                    {"total", memInfo.ullTotalPhys},
                    {"available", memInfo.ullAvailPhys},
                    {"usedPercent", memInfo.dwMemoryLoad},
                    {"appPrivateUsage", pmc.PrivateUsage}
                }},
                {"timestamp", GetTickCount64()}
            };

            // LOG METRICS FOR DEBUGGING
            // ctx_->log_info("Pulse: CPU " + std::to_string(cpu_total) + "%, RAM " + std::to_string(memInfo.dwMemoryLoad) + "%");

            return graft::PluginResult::from_value(stats);
        }

        if (method == "pulse.getNetworkStats") {
            // Placeholder for deep packet inspection or IO tracking
            return graft::PluginResult::from_value({{"status", "active"}, {"speed", "high-speed-bridge"}});
        }

        return graft::PluginResult::error("Unknown pulse method");
    }

    void on_shutdown() override {
        if (cpu_query_) PdhCloseQuery(cpu_query_);
    }

private:
    graft::PluginContext* ctx_ = nullptr;
    PDH_HQUERY cpu_query_ = nullptr;
    PDH_HCOUNTER cpu_counter_ = nullptr;
};

GRAFT_PLUGIN(PulsePlugin)
