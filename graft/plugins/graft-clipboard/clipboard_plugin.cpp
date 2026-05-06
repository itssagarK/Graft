#include "../../sdk/graft_plugin.h"
#include <nlohmann/json.hpp>
#include <windows.h>
#include <string>

using json = nlohmann::json;

static GraftContext* g_ctx = nullptr;

// Thread-safe result helper
static GraftValue make_result(const json& j) {
    thread_local std::string tl_buffer;
    tl_buffer = j.dump();
    return { tl_buffer.c_str() };
}

static std::wstring utf8_to_wide(const std::string& utf8) {
    if (utf8.empty()) return L"";
    int size = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
        static_cast<int>(utf8.size()), nullptr, 0);
    if (size <= 0) return L"";
    std::wstring result(size, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
        static_cast<int>(utf8.size()), &result[0], size);
    return result;
}

static std::string wide_to_utf8(const std::wstring& wide) {
    if (wide.empty()) return "";
    int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
        static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0) return "";
    std::string result(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
        static_cast<int>(wide.size()), &result[0], size, nullptr, nullptr);
    return result;
}

extern "C" {

void graft_plugin_init(GraftContext* ctx) {
    g_ctx = ctx;
    if (g_ctx) {
        g_ctx->log(GRAFT_LOG_INFO, "graft-clipboard plugin initialized");
    }
}

void graft_plugin_shutdown() {}

GraftValue graft_plugin_call(const char* method, const char* json_args) {
    std::string m(method);
    json args;
    try { args = json::parse(json_args); }
    catch (...) { return make_result({{"error", "Invalid JSON"}}); }

    if (m == "clipboard.writeText" || m == "writeText") {
        std::string text = args.value("text", "");
        // Use Unicode clipboard for proper international text support
        std::wstring wtext = utf8_to_wide(text);

        if (!OpenClipboard(nullptr)) {
            return make_result({{"error", "Failed to open clipboard"}});
        }

        EmptyClipboard();

        size_t byte_size = (wtext.size() + 1) * sizeof(wchar_t);
        HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, byte_size);
        if (hg) {
            wchar_t* dest = static_cast<wchar_t*>(GlobalLock(hg));
            if (dest) {
                memcpy(dest, wtext.c_str(), byte_size);
                GlobalUnlock(hg);
                SetClipboardData(CF_UNICODETEXT, hg);
            } else {
                GlobalFree(hg);
            }
        }
        CloseClipboard();
        return make_result({{"ok", true}});
    }
    else if (m == "clipboard.readText" || m == "readText") {
        if (!OpenClipboard(nullptr)) {
            return make_result({{"error", "Failed to open clipboard"}});
        }

        // Try Unicode first, fallback to ANSI
        HANDLE hData = GetClipboardData(CF_UNICODETEXT);
        if (hData) {
            wchar_t* pszText = static_cast<wchar_t*>(GlobalLock(hData));
            if (pszText) {
                std::wstring wtext(pszText);
                GlobalUnlock(hData);
                CloseClipboard();
                return make_result(wide_to_utf8(wtext));
            }
        }

        // Fallback to ANSI
        hData = GetClipboardData(CF_TEXT);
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
        return make_result("");
    }
    else if (m == "clipboard.hasText" || m == "hasText") {
        bool has = IsClipboardFormatAvailable(CF_UNICODETEXT) ||
                   IsClipboardFormatAvailable(CF_TEXT);
        return make_result({{"hasText", has}});
    }

    return make_result({{"error", "Unknown method: " + m}});
}

} // extern "C"
