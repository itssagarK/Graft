#include "core/updater.h"
#include "core/logger.h"
#include "core/helpers.h"
#include <windows.h>
#include <winhttp.h>
#include <nlohmann/json.hpp>
#include <fstream>

#pragma comment(lib, "winhttp.lib")

using json = nlohmann::json;

namespace graft {
namespace updater {

static std::string winhttp_get(const std::string& url) {
    std::string result;
    URL_COMPONENTS url_comp = { sizeof(URL_COMPONENTS) };
    url_comp.dwHostNameLength = (DWORD)-1;
    url_comp.dwUrlPathLength = (DWORD)-1;
    url_comp.dwExtraInfoLength = (DWORD)-1;

    std::wstring wurl = helpers::utf8_to_wide(url);
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &url_comp)) {
        return "";
    }

    std::wstring host(url_comp.lpszHostName, url_comp.dwHostNameLength);
    std::wstring path(url_comp.lpszUrlPath, url_comp.dwUrlPathLength);
    if (url_comp.lpszExtraInfo) path += url_comp.lpszExtraInfo;

    HINTERNET session = WinHttpOpen(L"GraftUpdater/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return "";

    HINTERNET connect = WinHttpConnect(session, host.c_str(), url_comp.nPort, 0);
    if (!connect) {
        WinHttpCloseHandle(session);
        return "";
    }

    DWORD flags = (url_comp.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET request = WinHttpOpenRequest(connect, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    
    if (request && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr)) {
        DWORD size = 0;
        do {
            if (!WinHttpQueryDataAvailable(request, &size)) break;
            if (size == 0) break;
            std::vector<char> buffer(size);
            DWORD downloaded = 0;
            if (WinHttpReadData(request, buffer.data(), size, &downloaded)) {
                result.append(buffer.data(), downloaded);
            }
        } while (size > 0);
    }

    if (request) WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return result;
}

UpdateManifest check_for_update(const std::string& url) {
    UpdateManifest manifest;
    try {
        std::string content = winhttp_get(url);
        if (content.empty()) return manifest;

        auto j = json::parse(content);
        manifest.version = j.value("version", "");
        manifest.url = j.value("url", "");
        manifest.notes = j.value("notes", "");
        manifest.size = j.value("size", (size_t)0);
        manifest.hash = j.value("hash", "");
    } catch (...) {
        GLOG_ERROR("Failed to parse update manifest from: " + url);
    }
    return manifest;
}

bool download_file(const std::string& url, const std::string& dest_path, DownloadProgressCallback progress) {
    URL_COMPONENTS url_comp = { sizeof(URL_COMPONENTS) };
    url_comp.dwHostNameLength = (DWORD)-1;
    url_comp.dwUrlPathLength = (DWORD)-1;
    url_comp.dwExtraInfoLength = (DWORD)-1;

    std::wstring wurl = helpers::utf8_to_wide(url);
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &url_comp)) return false;

    std::wstring host(url_comp.lpszHostName, url_comp.dwHostNameLength);
    std::wstring path(url_comp.lpszUrlPath, url_comp.dwUrlPathLength);
    if (url_comp.lpszExtraInfo) path += url_comp.lpszExtraInfo;

    HINTERNET session = WinHttpOpen(L"GraftUpdater/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET connect = WinHttpConnect(session, host.c_str(), url_comp.nPort, 0);
    DWORD flags = (url_comp.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET request = WinHttpOpenRequest(connect, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);

    bool success = false;
    if (request && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr)) {
        std::ofstream file(dest_path, std::ios::binary);
        if (file.is_open()) {
            DWORD total_size = 0;
            DWORD len = sizeof(total_size);
            WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &total_size, &len, nullptr);

            DWORD downloaded_total = 0;
            DWORD size = 0;
            do {
                if (!WinHttpQueryDataAvailable(request, &size)) break;
                if (size == 0) break;
                std::vector<char> buffer(size);
                DWORD downloaded = 0;
                if (WinHttpReadData(request, buffer.data(), size, &downloaded)) {
                    file.write(buffer.data(), downloaded);
                    downloaded_total += downloaded;
                    if (progress) progress(downloaded_total, total_size);
                }
            } while (size > 0);
            file.close();
            success = true;
        }
    }

    if (request) WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return success;
}

void apply_and_restart(const std::string& sidecar_path, const std::string& temp_file, const std::string& target_file) {
    std::string pid = std::to_string(GetCurrentProcessId());
    // Quote paths to handle spaces
    std::string cmd = "\"" + sidecar_path + "\" " + pid + " \"" + temp_file + "\" \"" + target_file + "\"";
    
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi = {};
    if (CreateProcessA(nullptr, const_cast<char*>(cmd.c_str()), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        // Main app must exit for sidecar to replace it
        exit(0);
    } else {
        GLOG_ERROR("Failed to launch updater sidecar: " + std::to_string(GetLastError()));
    }
}

} // namespace updater
} // namespace graft
