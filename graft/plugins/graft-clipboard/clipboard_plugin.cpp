#include <graft/graft_plugin_cpp.h>
#include <windows.h>

using json = nlohmann::json;

class ClipboardPlugin : public graft::Plugin {
public:
    void on_init(graft::PluginContext& ctx) override {
        ctx.log_info("graft-clipboard plugin initialized");
    }

    ::GraftValue on_call(const std::string& method, const json& args) override {
        if (method == "clipboard.writeText" || method == "writeText") {
            std::string text = args.value("text", "");
            std::wstring wtext = graft::Unicode::utf8_to_wide(text);

            if (!OpenClipboard(nullptr)) {
                return graft::PluginResult::error("Failed to open clipboard");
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
            return graft::PluginResult::ok();
        }
        else if (method == "clipboard.readText" || method == "readText") {
            if (!OpenClipboard(nullptr)) {
                return graft::PluginResult::error("Failed to open clipboard");
            }

            HANDLE hData = GetClipboardData(CF_UNICODETEXT);
            if (hData) {
                wchar_t* pszText = static_cast<wchar_t*>(GlobalLock(hData));
                if (pszText) {
                    std::wstring wtext(pszText);
                    GlobalUnlock(hData);
                    CloseClipboard();
                    return graft::PluginResult::from_value(graft::Unicode::wide_to_utf8(wtext));
                }
            }

            hData = GetClipboardData(CF_TEXT);
            if (hData) {
                char* pszText = static_cast<char*>(GlobalLock(hData));
                if (pszText) {
                    std::string text(pszText);
                    GlobalUnlock(hData);
                    CloseClipboard();
                    return graft::PluginResult::from_value(text);
                }
            }

            CloseClipboard();
            return graft::PluginResult::from_value("");
        }
        else if (method == "clipboard.hasText" || method == "hasText") {
            bool has = IsClipboardFormatAvailable(CF_UNICODETEXT) ||
                       IsClipboardFormatAvailable(CF_TEXT);
            return graft::PluginResult::from_value({{"hasText", has}});
        }

        return graft::PluginResult::error("Unknown method: " + method);
    }
};

GRAFT_PLUGIN(ClipboardPlugin)
