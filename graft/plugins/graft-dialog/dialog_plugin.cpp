#include <graft/graft_plugin_cpp.h>
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <vector>

#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")

using json = nlohmann::json;

class DialogPlugin : public graft::Plugin {
public:
    void on_init(graft::PluginContext& ctx) override {
        ctx.log_info("graft-dialog plugin initialized");
    }

    ::GraftValue on_call(const std::string& method, const json& args) override {
        if (method == "dialog.openFile" || method == "openFile") {
            std::string title = args.value("title", "Open File");
            std::string default_path = args.value("defaultPath", "");
            bool multi = args.value("multiSelections", false);

            wchar_t file_buffer[32768] = {};
            OPENFILENAMEW ofn = {};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = nullptr;
            ofn.lpstrFile = file_buffer;
            ofn.nMaxFile = sizeof(file_buffer) / sizeof(wchar_t);
            std::wstring w_title = graft::Unicode::utf8_to_wide(title);
            ofn.lpstrTitle = w_title.c_str();
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (multi) ofn.Flags |= OFN_ALLOWMULTISELECT | OFN_EXPLORER;

            std::wstring filter;
            if (args.contains("filters") && args["filters"].is_array()) {
                for (const auto& f : args["filters"]) {
                    std::string name = f.value("name", "Files");
                    filter += graft::Unicode::utf8_to_wide(name) + L'\0';
                    std::string exts;
                    if (f.contains("extensions") && f["extensions"].is_array()) {
                        for (size_t i = 0; i < f["extensions"].size(); i++) {
                            if (i > 0) exts += ";";
                            exts += "*." + f["extensions"][i].get<std::string>();
                        }
                    }
                    filter += graft::Unicode::utf8_to_wide(exts) + L'\0';
                }
            }
            filter += L"All Files\0*.*\0\0";
            ofn.lpstrFilter = filter.c_str();

            if (!default_path.empty()) {
                std::wstring w_path = graft::Unicode::utf8_to_wide(default_path);
                wcsncpy_s(file_buffer, w_path.c_str(), _countof(file_buffer));
            }

            if (GetOpenFileNameW(&ofn)) {
                if (multi) {
                    std::vector<std::string> files;
                    wchar_t* p = file_buffer;
                    std::wstring dir(p);
                    p += dir.size() + 1;
                    if (*p == 0) {
                        files.push_back(graft::Unicode::wide_to_utf8(dir));
                    } else {
                        while (*p) {
                            std::wstring filename(p);
                            files.push_back(graft::Unicode::wide_to_utf8(dir + L"\\" + filename));
                            p += filename.size() + 1;
                        }
                    }
                    return graft::PluginResult::from_value({{"files", files}});
                } else {
                    return graft::PluginResult::from_value({{"file", graft::Unicode::wide_to_utf8(file_buffer)}});
                }
            }
            return graft::PluginResult::from_value({{"cancelled", true}});
        }
        else if (method == "dialog.saveFile" || method == "saveFile") {
            std::string title = args.value("title", "Save File");
            std::string default_path = args.value("defaultPath", "");

            wchar_t file_buffer[MAX_PATH] = {};
            OPENFILENAMEW ofn = {};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = nullptr;
            ofn.lpstrFile = file_buffer;
            ofn.nMaxFile = MAX_PATH;
            std::wstring w_title = graft::Unicode::utf8_to_wide(title);
            ofn.lpstrTitle = w_title.c_str();
            ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;

            if (!default_path.empty()) {
                std::wstring w_path = graft::Unicode::utf8_to_wide(default_path);
                wcsncpy_s(file_buffer, w_path.c_str(), _countof(file_buffer));
            }

            if (GetSaveFileNameW(&ofn)) {
                return graft::PluginResult::from_value({{"file", graft::Unicode::wide_to_utf8(file_buffer)}});
            }
            return graft::PluginResult::from_value({{"cancelled", true}});
        }
        else if (method == "dialog.openFolder" || method == "openFolder") {
            std::string title = args.value("title", "Select Folder");

            BROWSEINFOW bi = {};
            std::wstring w_title = graft::Unicode::utf8_to_wide(title);
            bi.lpszTitle = w_title.c_str();
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

            LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
            if (pidl) {
                wchar_t path[MAX_PATH] = {};
                SHGetPathFromIDListW(pidl, path);
                CoTaskMemFree(pidl);
                return graft::PluginResult::from_value({{"folder", graft::Unicode::wide_to_utf8(path)}});
            }
            return graft::PluginResult::from_value({{"cancelled", true}});
        }
        else if (method == "dialog.showMessage" || method == "showMessage") {
            std::string title = args.value("title", "Message");
            std::string message = args.value("message", "");
            std::string type = args.value("type", "info");

            UINT flags = MB_OK;
            if (type == "warning") flags |= MB_ICONWARNING;
            else if (type == "error") flags |= MB_ICONERROR;
            else if (type == "question") flags = MB_YESNO | MB_ICONQUESTION;
            else flags |= MB_ICONINFORMATION;

            int result = MessageBoxW(nullptr,
                graft::Unicode::utf8_to_wide(message).c_str(),
                graft::Unicode::utf8_to_wide(title).c_str(),
                flags);

            std::string btn = "ok";
            if (result == IDYES) btn = "yes";
            else if (result == IDNO) btn = "no";
            else if (result == IDCANCEL) btn = "cancel";

            return graft::PluginResult::from_value({{"button", btn}});
        }
        else if (method == "dialog.showConfirm" || method == "showConfirm") {
            std::string message = args.value("message", "Are you sure?");
            std::string type = args.value("type", "question");

            UINT flags = MB_YESNO;
            if (type == "warning") flags |= MB_ICONWARNING;
            else if (type == "error") flags |= MB_ICONERROR;
            else flags |= MB_ICONQUESTION;

            int result = MessageBoxW(nullptr,
                graft::Unicode::utf8_to_wide(message).c_str(),
                L"Confirm",
                flags);

            return graft::PluginResult::from_value({{"confirmed", result == IDYES}});
        }

        return graft::PluginResult::error("Unknown method: " + method);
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

    void on_shutdown() override {
        // No explicit context needed here as we use ctx for logging in on_init
    }
};

GRAFT_PLUGIN(DialogPlugin)
