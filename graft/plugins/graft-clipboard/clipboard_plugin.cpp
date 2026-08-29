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
        else if (method == "clipboard.writeHtml" || method == "writeHtml") {
            std::string html = args.value("html", "");
            std::string text = args.value("text", "");
            if (text.empty()) text = html;

            if (!OpenClipboard(nullptr)) {
                return graft::PluginResult::error("Failed to open clipboard");
            }

            EmptyClipboard();

            // 1. Write CF_HTML
            UINT cfHtml = RegisterClipboardFormatA("HTML Format");
            std::string prefix = "<html><body><!--StartFragment-->";
            std::string suffix = "<!--EndFragment--></body></html>";
            std::string dummyHeader = 
                "Version:0.9\r\n"
                "StartHTML:00000000\r\n"
                "EndHTML:00000000\r\n"
                "StartFragment:00000000\r\n"
                "EndFragment:00000000\r\n";
            size_t startHtml = dummyHeader.length();
            size_t startFragment = startHtml + prefix.length();
            size_t endFragment = startFragment + html.length();
            size_t endHtml = endFragment + suffix.length();

            char headerBuf[128];
            snprintf(headerBuf, sizeof(headerBuf),
                "Version:0.9\r\n"
                "StartHTML:%08zu\r\n"
                "EndHTML:%08zu\r\n"
                "StartFragment:%08zu\r\n"
                "EndFragment:%08zu\r\n",
                startHtml, endHtml, startFragment, endFragment);

            std::string fullHtml = std::string(headerBuf) + prefix + html + suffix;
            HGLOBAL hgHtml = GlobalAlloc(GMEM_MOVEABLE, fullHtml.size() + 1);
            if (hgHtml) {
                char* dest = static_cast<char*>(GlobalLock(hgHtml));
                if (dest) {
                    memcpy(dest, fullHtml.c_str(), fullHtml.size() + 1);
                    GlobalUnlock(hgHtml);
                    SetClipboardData(cfHtml, hgHtml);
                } else {
                    GlobalFree(hgHtml);
                }
            }

            // 2. Write Plain Text Fallback
            std::wstring wtext = graft::Unicode::utf8_to_wide(text);
            size_t byte_size = (wtext.size() + 1) * sizeof(wchar_t);
            HGLOBAL hgText = GlobalAlloc(GMEM_MOVEABLE, byte_size);
            if (hgText) {
                wchar_t* dest = static_cast<wchar_t*>(GlobalLock(hgText));
                if (dest) {
                    memcpy(dest, wtext.c_str(), byte_size);
                    GlobalUnlock(hgText);
                    SetClipboardData(CF_UNICODETEXT, hgText);
                } else {
                    GlobalFree(hgText);
                }
            }

            CloseClipboard();
            return graft::PluginResult::ok();
        }
        else if (method == "clipboard.readHtml" || method == "readHtml") {
            if (!OpenClipboard(nullptr)) {
                return graft::PluginResult::error("Failed to open clipboard");
            }

            UINT cfHtml = RegisterClipboardFormatA("HTML Format");
            HANDLE hData = GetClipboardData(cfHtml);
            if (hData) {
                const char* raw = static_cast<const char*>(GlobalLock(hData));
                if (raw) {
                    std::string s(raw);
                    GlobalUnlock(hData);
                    CloseClipboard();

                    size_t startFrag = s.find("<!--StartFragment-->");
                    size_t endFrag = s.find("<!--EndFragment-->");
                    if (startFrag != std::string::npos && endFrag != std::string::npos && endFrag > startFrag) {
                        startFrag += strlen("<!--StartFragment-->");
                        return graft::PluginResult::from_value(s.substr(startFrag, endFrag - startFrag));
                    }
                    return graft::PluginResult::from_value(s);
                }
            }

            CloseClipboard();
            return graft::PluginResult::from_value("");
        }
        else if (method == "clipboard.hasHtml" || method == "hasHtml") {
            UINT cfHtml = RegisterClipboardFormatA("HTML Format");
            bool has = IsClipboardFormatAvailable(cfHtml);
            return graft::PluginResult::from_value({{"hasHtml", has}});
        }
        else if (method == "clipboard.clear" || method == "clear") {
            if (OpenClipboard(nullptr)) {
                EmptyClipboard();
                CloseClipboard();
                return graft::PluginResult::ok();
            }
            return graft::PluginResult::error("Failed to open clipboard");
        }

        return graft::PluginResult::error("Unknown method: " + method);
    }
};

GRAFT_PLUGIN(ClipboardPlugin)
