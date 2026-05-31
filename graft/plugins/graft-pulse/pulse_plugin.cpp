#include <graft/graft_plugin_cpp.h>
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <vector>
#include <string>
#include <psapi.h>
#include <thread>

#pragma comment(lib, "pdh.lib")

using json = nlohmann::json;

class PulsePlugin : public graft::Plugin {
public:
    void on_init(graft::PluginContext& ctx) override {
        ctx_ = &ctx;
        
        // Initialize PDH Query
        if (PdhOpenQuery(NULL, NULL, &cpu_query_) == ERROR_SUCCESS) {
            // Use Index-based counter for universal support (238 is Processor, 6 is % Processor Time)
            // But we'll try the named one first as a fallback
            if (PdhAddCounterW(cpu_query_, L"\\Processor(_Total)\\% Processor Time", NULL, &cpu_counter_) != ERROR_SUCCESS) {
                // Try localized index if string fails
                PdhAddCounterW(cpu_query_, L"\\238(_Total)\\6", NULL, &cpu_counter_);
            }
            
            // First collect to initialize the interval
            PdhCollectQueryData(cpu_query_);
        }
        
        ctx.log_info("Graft Pulse: High-Performance monitoring active.");
    }

    ::GraftValue on_call(const std::string& method, const json& args) override {
        if (method == "pulse.getRealtimeMetrics") {
            // 1. CPU Usage
            double cpu_total = 0.0;
            if (cpu_query_ && cpu_counter_) {
                PDH_FMT_COUNTERVALUE counterVal;
                PdhCollectQueryData(cpu_query_);
                HRESULT hr = PdhGetFormattedCounterValue(cpu_counter_, PDH_FMT_DOUBLE, NULL, &counterVal);
                if (SUCCEEDED(hr) && (counterVal.CStatus == PDH_CSTATUS_VALID_DATA || counterVal.CStatus == PDH_CSTATUS_NEW_DATA)) {
                    cpu_total = counterVal.doubleValue;
                }
            }

            // 2. RAM Usage
            MEMORYSTATUSEX memInfo;
            memInfo.dwLength = sizeof(MEMORYSTATUSEX);
            GlobalMemoryStatusEx(&memInfo);

            // 3. Process Specifics
            PROCESS_MEMORY_COUNTERS_EX pmc;
            GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc));

            json stats = {
                {"cpu", {
                    {"total", (std::max)(0.0, cpu_total)},
                    {"threads", std::thread::hardware_concurrency()}
                }},
                {"memory", {
                    {"total", memInfo.ullTotalPhys},
                    {"available", memInfo.ullAvailPhys},
                    {"usedPercent", (int)memInfo.dwMemoryLoad},
                    {"appPrivateUsage", pmc.PrivateUsage}
                }},
                {"timestamp", GetTickCount64()}
            };

            return graft::PluginResult::from_value(stats);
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
