#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#include <shlobj.h>
#include <userenv.h>
#include <shellapi.h>
#include <wininet.h>
#include <mmsystem.h>

#pragma comment(lib, "userenv.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")
#elif defined(__APPLE__)
#include <sys/types.h>
#include <sys/sysctl.h>
#include <mach/mach.h>
#include <pwd.h>
#include <unistd.h>
#elif defined(__linux__)
#include <sys/sysinfo.h>
#include <pwd.h>
#include <unistd.h>
#endif

#include <graft/graft_plugin_cpp.h>
#include <vector>
#include <filesystem>
#include <string>
#include <fstream>
#include <sstream>
#include <array>
#include <memory>

using json = nlohmann::json;

class OSPlugin : public graft::Plugin {
public:
    void on_init(graft::PluginContext& ctx) override {
        ctx_ = &ctx;
        ctx.log_info("graft-os plugin initialized");
    }

    ::GraftValue on_call(const std::string& method, const json& args) override {
#ifdef _WIN32
        if (method == "os.getPlatform") return graft::PluginResult::from_value("windows");
#elif defined(__APPLE__)
        if (method == "os.getPlatform") return graft::PluginResult::from_value("macos");
#else
        if (method == "os.getPlatform") return graft::PluginResult::from_value("linux");
#endif
        
        if (method == "os.getHomeDir") {
#ifdef _WIN32
            wchar_t path[MAX_PATH] = {};
            SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, path);
            return graft::PluginResult::from_value(graft::Unicode::wide_to_utf8(path));
#else
            const char* home = getenv("HOME");
            if (!home) {
                struct passwd* pw = getpwuid(getuid());
                home = pw->pw_dir;
            }
            return graft::PluginResult::from_value(home ? home : "");
#endif
        }

        if (method == "os.getPaths") {
#ifdef _WIN32
            wchar_t appdata[MAX_PATH] = {};
            SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appdata);
            
            wchar_t desktop[MAX_PATH] = {};
            SHGetFolderPathW(nullptr, CSIDL_DESKTOP, nullptr, 0, desktop);

            wchar_t documents[MAX_PATH] = {};
            SHGetFolderPathW(nullptr, CSIDL_MYDOCUMENTS, nullptr, 0, documents);

            wchar_t temp[MAX_PATH] = {};
            GetTempPathW(MAX_PATH, temp);

            json j = {
                {"appData", graft::Unicode::wide_to_utf8(appdata)},
                {"desktop", graft::Unicode::wide_to_utf8(desktop)},
                {"documents", graft::Unicode::wide_to_utf8(documents)},
                {"temp", graft::Unicode::wide_to_utf8(temp)},
                {"app", graft::Unicode::wide_to_utf8(graft::Unicode::utf8_to_wide(ctx_->get_app_path()))}
            };
            return graft::PluginResult::from_value(j);
#else
            return graft::PluginResult::error("os.getPaths not implemented on this platform");
#endif
        }

        if (method == "os.getSystemInfo") {
#ifdef _WIN32
            SYSTEM_INFO si;
            GetSystemInfo(&si);
            MEMORYSTATUSEX ms = { sizeof(ms) };
            GlobalMemoryStatusEx(&ms);

            json j = {
                {"arch", si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64 ? "x64" : "x86"},
                {"cores", si.dwNumberOfProcessors},
                {"totalRam", ms.ullTotalPhys},
                {"freeRam", ms.ullAvailPhys}
            };
            return graft::PluginResult::from_value(j);
#else
            return graft::PluginResult::error("os.getSystemInfo not implemented on this platform");
#endif
        }

        if (method == "os.getPowerStatus") {
#ifdef _WIN32
            SYSTEM_POWER_STATUS sps;
            if (GetSystemPowerStatus(&sps)) {
                json j = {
                    {"charging", sps.ACLineStatus == 1},
                    {"batteryPercent", sps.BatteryLifePercent},
                    {"powerSaver", (sps.SystemStatusFlag & 1) != 0}
                };
                return graft::PluginResult::from_value(j);
            }
#endif
            return graft::PluginResult::error("Failed to get power status");
        }

        if (method == "os.showNotification") {
#ifdef _WIN32
            std::string title = args.value("title", "Graft");
            std::string message = args.value("message", "");
            // Simple MessageBox for now as a notification fallback
            MessageBoxW(nullptr, graft::Unicode::utf8_to_wide(message).c_str(), 
                       graft::Unicode::utf8_to_wide(title).c_str(), MB_OK | MB_ICONINFORMATION);
            return graft::PluginResult::ok();
#else
            return graft::PluginResult::error("os.showNotification not implemented on this platform");
#endif
        }

        if (method == "os.openPath") {
#ifdef _WIN32
            std::string path = args.value("path", "");
            ShellExecuteW(nullptr, L"open", graft::Unicode::utf8_to_wide(path).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return graft::PluginResult::ok();
#else
            return graft::PluginResult::error("os.openPath not implemented on this platform");
#endif
        }

        if (method == "os.showItemInFolder") {
#ifdef _WIN32
            std::string path = args.value("path", "");
            ShellExecuteW(nullptr, L"explore", graft::Unicode::utf8_to_wide(path).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return graft::PluginResult::ok();
#else
            return graft::PluginResult::error("os.showItemInFolder not implemented on this platform");
#endif
        }

        if (method == "os.registerShortcut") {
#ifdef _WIN32
            int id = args.value("id", 0);
            int modifiers = args.value("modifiers", 0);
            int vk = args.value("vk", 0);
            if (RegisterHotKey(nullptr, id, modifiers, vk)) return graft::PluginResult::ok();
            return graft::PluginResult::error("Hotkey registration failed");
#else
            return graft::PluginResult::error("os.registerShortcut not implemented on this platform");
#endif
        }

        if (method == "os.execCommand" || method == "execCommand") {
            std::string cmd = args.value("cmd", "");
            if (cmd.empty()) return graft::PluginResult::error("Command is required");
#ifdef _WIN32
            FILE* pipe = _popen(cmd.c_str(), "r");
#else
            FILE* pipe = popen(cmd.c_str(), "r");
#endif
            if (!pipe) return graft::PluginResult::error("Failed to execute command");
            char buffer[256];
            std::string result = "";
            while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
                result += buffer;
            }
#ifdef _WIN32
            int exitCode = _pclose(pipe);
#else
            int exitCode = pclose(pipe);
#endif
            json j = {{"output", result}, {"exitCode", exitCode}};
            return graft::PluginResult::from_value(j);
        }

        if (method == "os.getEnv" || method == "getEnv") {
            std::string key = args.value("key", "");
            if (key.empty()) return graft::PluginResult::error("Key is required");
            const char* val = std::getenv(key.c_str());
            return graft::PluginResult::from_value(val ? std::string(val) : "");
        }

        if (method == "os.setEnv" || method == "setEnv") {
            std::string key = args.value("key", "");
            std::string value = args.value("value", "");
            if (key.empty()) return graft::PluginResult::error("Key is required");
#ifdef _WIN32
            _putenv_s(key.c_str(), value.c_str());
#else
            setenv(key.c_str(), value.c_str(), 1);
#endif
            return graft::PluginResult::ok();
        }

        if (method == "os.getArch" || method == "getArch") {
#ifdef _WIN32
            SYSTEM_INFO si;
            GetSystemInfo(&si);
            return graft::PluginResult::from_value(si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64 ? "x64" : "x86");
#else
            return graft::PluginResult::from_value("x64");
#endif
        }

        if (method == "os.getTempDir" || method == "getTempDir") {
#ifdef _WIN32
            wchar_t temp[MAX_PATH] = {};
            GetTempPathW(MAX_PATH, temp);
            return graft::PluginResult::from_value(graft::Unicode::wide_to_utf8(temp));
#else
            const char* tmp = std::getenv("TMPDIR");
            return graft::PluginResult::from_value(tmp ? tmp : "/tmp");
#endif
        }

        if (method == "os.getHostname" || method == "getHostname") {
#ifdef _WIN32
            wchar_t buf[256] = {};
            DWORD size = 256;
            GetComputerNameW(buf, &size);
            return graft::PluginResult::from_value(graft::Unicode::wide_to_utf8(buf));
#else
            char buf[256] = {};
            gethostname(buf, sizeof(buf));
            return graft::PluginResult::from_value(std::string(buf));
#endif
        }

        if (method == "os.beep" || method == "beep") {
#ifdef _WIN32
            DWORD freq = args.value("frequency", (DWORD)750);
            DWORD duration = args.value("duration", (DWORD)200);
            Beep(freq, duration);
            return graft::PluginResult::ok();
#else
            return graft::PluginResult::error("os.beep not supported on this platform");
#endif
        }

        if (method == "os.playSystemSound" || method == "playSystemSound") {
#ifdef _WIN32
            std::string type = args.value("type", "ok");
            UINT uType = MB_OK;
            if (type == "asterisk" || type == "info") uType = MB_ICONASTERISK;
            else if (type == "exclamation" || type == "warn") uType = MB_ICONEXCLAMATION;
            else if (type == "hand" || type == "error") uType = MB_ICONHAND;
            else if (type == "question") uType = MB_ICONQUESTION;
            MessageBeep(uType);
            return graft::PluginResult::ok();
#else
            return graft::PluginResult::error("os.playSystemSound not supported on this platform");
#endif
        }

        if (method == "os.playAudioFile" || method == "playAudioFile") {
#ifdef _WIN32
            std::string path = args.value("path", "");
            bool sync = args.value("sync", false);
            if (path.empty()) return graft::PluginResult::error("Audio path is required");
            std::wstring wpath = graft::Unicode::utf8_to_wide(path);
            DWORD flags = SND_FILENAME | (sync ? SND_SYNC : SND_ASYNC);
            if (PlaySoundW(wpath.c_str(), NULL, flags)) {
                return graft::PluginResult::ok();
            }
            return graft::PluginResult::error("Failed to play audio file");
#else
            return graft::PluginResult::error("os.playAudioFile not supported on this platform");
#endif
        }

        if (method == "os.getNetworkStatus" || method == "getNetworkStatus" || method == "network.getStatus") {
#ifdef _WIN32
            DWORD flags = 0;
            BOOL connected = InternetGetConnectedState(&flags, 0);
            json status = {
                {"isConnected", connected != FALSE},
                {"isConfigured", (flags & INTERNET_CONNECTION_CONFIGURED) != 0},
                {"isLan", (flags & INTERNET_CONNECTION_LAN) != 0},
                {"isModem", (flags & INTERNET_CONNECTION_MODEM) != 0},
                {"isProxy", (flags & INTERNET_CONNECTION_PROXY) != 0}
            };
            return graft::PluginResult::from_value(status);
#else
            return graft::PluginResult::from_value({{"isConnected", true}});
#endif
        }

        if (method == "os.getNetworkInterfaces" || method == "getNetworkInterfaces" || method == "network.getInterfaces") {
#ifdef _WIN32
            ULONG outBufLen = 15000;
            std::vector<BYTE> buffer(outBufLen);
            PIP_ADAPTER_ADDRESSES pAddresses = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());

            DWORD dwRetVal = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, nullptr, pAddresses, &outBufLen);
            if (dwRetVal == ERROR_BUFFER_OVERFLOW) {
                buffer.resize(outBufLen);
                pAddresses = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
                dwRetVal = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, nullptr, pAddresses, &outBufLen);
            }

            json result = json::array();
            if (dwRetVal == NO_ERROR) {
                for (PIP_ADAPTER_ADDRESSES pCurr = pAddresses; pCurr != nullptr; pCurr = pCurr->Next) {
                    json iface;
                    iface["name"] = graft::Unicode::wide_to_utf8(pCurr->FriendlyName ? pCurr->FriendlyName : L"");
                    iface["description"] = graft::Unicode::wide_to_utf8(pCurr->Description ? pCurr->Description : L"");
                    iface["status"] = (pCurr->OperStatus == IfOperStatusUp) ? "up" : "down";
                    iface["isPhysical"] = (pCurr->IfType == IF_TYPE_ETHERNET_CSMACD || pCurr->IfType == IF_TYPE_IEEE80211);
                    
                    // MAC Address
                    char mac[18] = {0};
                    if (pCurr->PhysicalAddressLength == 6) {
                        snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
                            pCurr->PhysicalAddress[0], pCurr->PhysicalAddress[1], pCurr->PhysicalAddress[2],
                            pCurr->PhysicalAddress[3], pCurr->PhysicalAddress[4], pCurr->PhysicalAddress[5]);
                    }
                    iface["mac"] = std::string(mac);

                    // IP Addresses
                    std::vector<std::string> ipv4s;
                    std::vector<std::string> ipv6s;
                    for (PIP_ADAPTER_UNICAST_ADDRESS pUnicast = pCurr->FirstUnicastAddress; pUnicast != nullptr; pUnicast = pUnicast->Next) {
                        sockaddr* sa = pUnicast->Address.lpSockaddr;
                        if (sa->sa_family == AF_INET) {
                            char ipStr[INET_ADDRSTRLEN] = {0};
                            sockaddr_in* sin = reinterpret_cast<sockaddr_in*>(sa);
                            inet_ntop(AF_INET, &(sin->sin_addr), ipStr, sizeof(ipStr));
                            ipv4s.push_back(ipStr);
                        } else if (sa->sa_family == AF_INET6) {
                            char ipStr[INET6_ADDRSTRLEN] = {0};
                            sockaddr_in6* sin6 = reinterpret_cast<sockaddr_in6*>(sa);
                            inet_ntop(AF_INET6, &(sin6->sin6_addr), ipStr, sizeof(ipStr));
                            ipv6s.push_back(ipStr);
                        }
                    }
                    iface["ipv4"] = ipv4s;
                    iface["ipv6"] = ipv6s;
                    result.push_back(iface);
                }
            }
            return graft::PluginResult::from_value(result);
#else
            return graft::PluginResult::from_value(json::array());
#endif
        }

        return graft::PluginResult::error("Unknown method: " + method);
    }

    void on_shutdown() override {
        ctx_->log_info("graft-os plugin shutting down");
    }

private:
    graft::PluginContext* ctx_ = nullptr;
};

GRAFT_PLUGIN(OSPlugin)
