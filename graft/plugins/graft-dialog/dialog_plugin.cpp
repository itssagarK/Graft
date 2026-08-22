#include <graft/graft_plugin_cpp.h>
#include <windows.h>
#include <shlobj.h>
#include <commdlg.h>
#include <string>
#include <vector>

using json = nlohmann::json;

class DialogPlugin : public graft::Plugin {
public:
    void on_init(graft::PluginContext& ctx) override {
        ctx_ = &ctx;
        ctx.log_info("graft-dialog plugin initialized");
    }

    ::GraftValue on_call(const std::string& method, const json& args) override {
        if (method == "dialog.openFile" || method == "openFile") {
            OPENFILENAMEW ofn = { sizeof(ofn) };
            wchar_t szFile[MAX_PATH] = { 0 };
            ofn.lpstrFile = szFile;
            ofn.nMaxFile = sizeof(szFile) / sizeof(wchar_t);
            ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

            if (GetOpenFileNameW(&ofn)) {
                return graft::PluginResult::from_value(graft::Unicode::wide_to_utf8(szFile));
            }
            return graft::PluginResult::error("Dialog cancelled");
        }

        if (method == "dialog.openFolder" || method == "openFolder") {
            BROWSEINFOW bi = { 0 };
            wchar_t szBuffer[MAX_PATH] = { 0 };
            bi.pszDisplayName = szBuffer;
            bi.lpszTitle = L"Select Folder";
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

            LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
            if (pidl != nullptr) {
                wchar_t szPath[MAX_PATH] = { 0 };
                if (SHGetPathFromIDListW(pidl, szPath)) {
                    CoTaskMemFree(pidl);
                    return graft::PluginResult::from_value(graft::Unicode::wide_to_utf8(szPath));
                }
                CoTaskMemFree(pidl);
            }
            return graft::PluginResult::error("Dialog cancelled");
        }

        if (method == "dialog.saveFile" || method == "saveFile") {
            OPENFILENAMEW ofn = { sizeof(ofn) };
            wchar_t szFile[MAX_PATH] = { 0 };
            ofn.lpstrFile = szFile;
            ofn.nMaxFile = sizeof(szFile) / sizeof(wchar_t);
            ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT;

            if (GetSaveFileNameW(&ofn)) {
                return graft::PluginResult::from_value(graft::Unicode::wide_to_utf8(szFile));
            }
            return graft::PluginResult::error("Dialog cancelled");
        }

        if (method == "dialog.showMessage" || method == "showMessage") {
            std::string title = args.value("title", "Graft");
            std::string message = args.value("message", "");
            MessageBoxW(nullptr, graft::Unicode::utf8_to_wide(message).c_str(), 
                       graft::Unicode::utf8_to_wide(title).c_str(), MB_OK | MB_ICONINFORMATION);
            return graft::PluginResult::ok();
        }

        if (method == "dialog.showConfirm" || method == "showConfirm") {
            std::string message = args.value("message", "Are you sure?");
            int res = MessageBoxW(nullptr, graft::Unicode::utf8_to_wide(message).c_str(), 
                                L"Confirm", MB_YESNO | MB_ICONQUESTION);
            return graft::PluginResult::from_value(res == IDYES);
        }

        if (method == "dialog.pickColor" || method == "pickColor") {
            CHOOSECOLORW cc = { sizeof(cc) };
            static COLORREF custom_colors[16] = {};
            cc.lpCustColors = custom_colors;
            cc.Flags = CC_FULLOPEN | CC_RGBINIT;

            if (ChooseColorW(&cc)) {
                char hex[8];
                snprintf(hex, sizeof(hex), "#%02x%02x%02x", 
                        GetRValue(cc.rgbResult), GetGValue(cc.rgbResult), GetBValue(cc.rgbResult));
                return graft::PluginResult::from_value(std::string(hex));
            }
            return graft::PluginResult::error("Dialog cancelled");
        }

        if (method == "dialog.pickFont" || method == "pickFont") {
            LOGFONTW lf = {};
            CHOOSEFONTW cf = { sizeof(cf) };
            cf.lpLogFont = &lf;
            cf.Flags = CF_SCREENFONTS | CF_EFFECTS;

            if (ChooseFontW(&cf)) {
                json j = {
                    {"family", graft::Unicode::wide_to_utf8(lf.lfFaceName)},
                    {"size", cf.iPointSize / 10},
                    {"bold", lf.lfWeight >= FW_BOLD},
                    {"italic", lf.lfItalic != 0}
                };
                return graft::PluginResult::from_value(j);
            }
            return graft::PluginResult::error("Dialog cancelled");
        }

        return graft::PluginResult::error("Unknown method: " + method);
    }

    void on_shutdown() override {
        ctx_->log_info("graft-dialog plugin shutting down");
    }

private:
    graft::PluginContext* ctx_ = nullptr;
};

GRAFT_PLUGIN(DialogPlugin)
