#include "../../sdk/graft_plugin.h"
#include <nlohmann/json.hpp>
#include <windows.h>
#include <string>

using json = nlohmann::json;

static GraftContext* g_ctx = nullptr;

GraftValue make_result(const json& j) {
    static std::string last_result;
    last_result = j.dump();
    return { last_result.c_str() };
}

extern "C" {

void graft_plugin_init(GraftContext* ctx) { g_ctx = ctx; }
void graft_plugin_shutdown() {}

GraftValue graft_plugin_call(const char* method, const char* json_args) {
    std::string m(method);
    json args;
    try { args = json::parse(json_args); } catch (...) { return make_result({{"error", "Invalid JSON"}}); }

    if (m == "clipboard.writeText" || m == "writeText") {
        std::string text = args.value("text", "");
        if (OpenClipboard(nullptr)) {
            EmptyClipboard();
            HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
            if (hg) {
                memcpy(GlobalLock(hg), text.c_str(), text.size() + 1);
                GlobalUnlock(hg);
                SetClipboardData(CF_TEXT, hg);
            }
            CloseClipboard();
            return make_result({{"ok", true}});
        }
        return make_result({{"error", "Failed to open clipboard"}});
    }
    else if (m == "clipboard.readText" || m == "readText") {
        if (OpenClipboard(nullptr)) {
            HANDLE hData = GetClipboardData(CF_TEXT);
            if (hData) {
                char* pszText = static_cast<char*>(GlobalLock(hData));
                if (pszText) {
                    std::string text(pszText);
                    GlobalUnlock(hData);
                    CloseClipboard();
                    return make_result(text);
                }
            }
            CloseClipboard();
        }
        return make_result("");
    }

    return make_result({{"error", "Unknown method"}});
}

}

