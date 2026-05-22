#include <graft/graft_plugin.h>
#include <nlohmann/json.hpp>
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <string>
#include <vector>

#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")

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
        g_ctx->log(GRAFT_LOG_INFO, "graft-dialog plugin initialized");
    }
}

void graft_plugin_shutdown() {
    if (g_ctx) {
        g_ctx->log(GRAFT_LOG_INFO, "graft-dialog plugin shutting down");
    }
}

GraftValue graft_plugin_call(const char* method, const char* json_args) {
    std::string m(method);
    json args;
    try { args = json::parse(json_args); }
    catch (...) { return make_result({{"error", "Invalid JSON arguments"}}); }

    if (m == "dialog.openFile" || m == "openFile") {
        std::string title = args.value("title", "Open File");
        std::string default_path = args.value("defaultPath", "");
        bool multi = args.value("multiSelections", false);

        wchar_t file_buffer[32768] = {};
        OPENFILENAMEW ofn = {};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = nullptr;
        ofn.lpstrFile = file_buffer;
        ofn.nMaxFile = sizeof(file_buffer) / sizeof(wchar_t);
        std::wstring w_title = utf8_to_wide(title);
        ofn.lpstrTitle = w_title.c_str();
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (multi) ofn.Flags |= OFN_ALLOWMULTISELECT | OFN_EXPLORER;

        // Build filter string from args
        std::wstring filter;
        if (args.contains("filters") && args["filters"].is_array()) {
            for (const auto& f : args["filters"]) {
                std::string name = f.value("name", "Files");
                filter += utf8_to_wide(name) + L'\0';
                std::string exts;
                if (f.contains("extensions") && f["extensions"].is_array()) {
                    for (size_t i = 0; i < f["extensions"].size(); i++) {
                        if (i > 0) exts += ";";
                        exts += "*." + f["extensions"][i].get<std::string>();
                    }
                }
                filter += utf8_to_wide(exts) + L'\0';
            }
        }
        filter += L"All Files\0*.*\0\0";
        ofn.lpstrFilter = filter.c_str();

        if (!default_path.empty()) {
            std::wstring w_path = utf8_to_wide(default_path);
            wcsncpy_s(file_buffer, w_path.c_str(), w_path.size());
        }

        if (GetOpenFileNameW(&ofn)) {
            if (multi) {
                std::vector<std::string> files;
                wchar_t* p = file_buffer;
                std::wstring dir(p);
                p += dir.size() + 1;
                if (*p == 0) {
                    // Single file selected
                    files.push_back(wide_to_utf8(dir));
                } else {
                    while (*p) {
                        std::wstring filename(p);
                        files.push_back(wide_to_utf8(dir + L"\\" + filename));
                        p += filename.size() + 1;
                    }
                }
                return make_result({{"files", files}});
            } else {
                return make_result({{"file", wide_to_utf8(file_buffer)}});
            }
        }
        return make_result({{"cancelled", true}});
    }
    else if (m == "dialog.saveFile" || m == "saveFile") {
        std::string title = args.value("title", "Save File");
        std::string default_path = args.value("defaultPath", "");

        wchar_t file_buffer[MAX_PATH] = {};
        OPENFILENAMEW ofn = {};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = nullptr;
        ofn.lpstrFile = file_buffer;
        ofn.nMaxFile = MAX_PATH;
        std::wstring w_title = utf8_to_wide(title);
        ofn.lpstrTitle = w_title.c_str();
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;

        if (!default_path.empty()) {
            std::wstring w_path = utf8_to_wide(default_path);
            wcsncpy_s(file_buffer, w_path.c_str(), w_path.size());
        }

        if (GetSaveFileNameW(&ofn)) {
            return make_result({{"file", wide_to_utf8(file_buffer)}});
        }
        return make_result({{"cancelled", true}});
    }
    else if (m == "dialog.openFolder" || m == "openFolder") {
        std::string title = args.value("title", "Select Folder");

        BROWSEINFOW bi = {};
        std::wstring w_title = utf8_to_wide(title);
        bi.lpszTitle = w_title.c_str();
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

        LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
        if (pidl) {
            wchar_t path[MAX_PATH] = {};
            SHGetPathFromIDListW(pidl, path);
            CoTaskMemFree(pidl);
            return make_result({{"folder", wide_to_utf8(path)}});
        }
        return make_result({{"cancelled", true}});
    }
    else if (m == "dialog.showMessage" || m == "showMessage") {
        std::string title = args.value("title", "Message");
        std::string message = args.value("message", "");
        std::string type = args.value("type", "info");

        UINT flags = MB_OK;
        if (type == "warning") flags |= MB_ICONWARNING;
        else if (type == "error") flags |= MB_ICONERROR;
        else if (type == "question") flags = MB_YESNO | MB_ICONQUESTION;
        else flags |= MB_ICONINFORMATION;

        int result = MessageBoxW(nullptr,
            utf8_to_wide(message).c_str(),
            utf8_to_wide(title).c_str(),
            flags);

        std::string btn = "ok";
        if (result == IDYES) btn = "yes";
        else if (result == IDNO) btn = "no";
        else if (result == IDCANCEL) btn = "cancel";

        return make_result({{"button", btn}});
    }
    else if (m == "dialog.showConfirm" || m == "showConfirm") {
        std::string message = args.value("message", "Are you sure?");
        std::string type = args.value("type", "question");

        UINT flags = MB_YESNO;
        if (type == "warning") flags |= MB_ICONWARNING;
        else if (type == "error") flags |= MB_ICONERROR;
        else flags |= MB_ICONQUESTION;

        int result = MessageBoxW(nullptr,
            utf8_to_wide(message).c_str(),
            L"Confirm",
            flags);

        return make_result({{"confirmed", result == IDYES}});
    }
    else if (m == "dialog.pickColor" || m == "pickColor") {
        CHOOSECOLORW cc = { sizeof(cc) };
        static COLORREF custom_colors[16] = {};
        cc.hwndOwner = nullptr;
        cc.lpCustColors = custom_colors;
        cc.Flags = CC_FULLOPEN | CC_RGBINIT;

        if (ChooseColorW(&cc)) {
            char hex[8];
            snprintf(hex, sizeof(hex), "#%02x%02x%02x",
                GetRValue(cc.rgbResult),
                GetGValue(cc.rgbResult),
                GetBValue(cc.rgbResult));
            return make_result({{"color", std::string(hex)}});
        }
        return make_result({{"cancelled", true}});
    }
    else if (m == "dialog.pickFont" || m == "pickFont") {
        LOGFONTW lf = {};
        CHOOSEFONTW cf = { sizeof(cf) };
        cf.lpLogFont = &lf;
        cf.Flags = CF_SCREENFONTS | CF_EFFECTS;

        if (ChooseFontW(&cf)) {
            return make_result({
                {"family", wide_to_utf8(lf.lfFaceName)},
                {"size", cf.iPointSize / 10},
                {"bold", lf.lfWeight >= FW_BOLD},
                {"italic", lf.lfItalic != 0}
            });
        }
        return make_result({{"cancelled", true}});
    }

    return make_result({{"error", "Unknown method: " + m}});
}

} // extern "C"
