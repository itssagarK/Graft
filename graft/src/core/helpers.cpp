#include "helpers.h"
#include <sstream>
#include <cctype>
#include <algorithm>
#include <filesystem>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")

#ifndef NT_SUCCESS
#define NT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)
#endif
#endif

namespace graft {
namespace helpers {

std::vector<std::string> split(const std::string& str, char delimiter) {
    std::vector<std::string> tokens;
    std::stringstream ss(str);
    std::string token;
    while (std::getline(ss, token, delimiter)) {
        if (!token.empty()) {
            tokens.push_back(token);
        }
    }
    return tokens;
}

std::string trim(const std::string& str) {
    size_t start = str.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = str.find_last_not_of(" \t\r\n");
    return str.substr(start, end - start + 1);
}

std::string to_lower(const std::string& str) {
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

bool starts_with(const std::string& str, const std::string& prefix) {
    return str.size() >= prefix.size() &&
           str.compare(0, prefix.size(), prefix) == 0;
}

bool ends_with(const std::string& str, const std::string& suffix) {
    return str.size() >= suffix.size() &&
           str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
}

std::string url_decode(const std::string& encoded) {
    std::string result;
    result.reserve(encoded.size());
    for (size_t i = 0; i < encoded.size(); i++) {
        if (encoded[i] == '%' && i + 2 < encoded.size()) {
            char hi = encoded[i + 1];
            char lo = encoded[i + 2];
            
            auto hex_to_int = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };

            int h = hex_to_int(hi);
            int l = hex_to_int(lo);

            if (h != -1 && l != -1) {
                result += static_cast<char>((h << 4) | l);
                i += 2;
            } else {
                result += '%';
            }
        } else if (encoded[i] == '+') {
            result += ' ';
        } else {
            result += encoded[i];
        }
    }
    return result;
}

std::string url_encode(const std::string& decoded) {
    std::ostringstream oss;
    for (unsigned char c : decoded) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            oss << c;
        } else {
            oss << '%' << std::hex << std::uppercase
                << static_cast<int>(c >> 4)
                << static_cast<int>(c & 0x0F);
        }
    }
    return oss.str();
}

std::string normalize_path(const std::string& path) {
    try {
        // Use std::filesystem for proper path canonicalization
        std::filesystem::path p(path);
        // Lexically normalize to resolve . and .. without touching the filesystem
        std::filesystem::path normalized = p.lexically_normal();
        std::string result = normalized.string();
        // Normalize separators to forward slash
        std::replace(result.begin(), result.end(), '\\', '/');
        // Remove trailing slash
        if (result.size() > 1 && result.back() == '/') {
            result.pop_back();
        }
        return result;
    } catch (...) {
        return path;
    }
}

std::string join_path(const std::string& base, const std::string& relative) {
    std::filesystem::path result = std::filesystem::path(base) / relative;
    return normalize_path(result.string());
}

std::string get_extension(const std::string& path) {
    std::filesystem::path p(path);
    return p.extension().string();
}

std::string get_filename(const std::string& path) {
    std::filesystem::path p(path);
    return p.filename().string();
}

std::string get_directory(const std::string& path) {
    std::filesystem::path p(path);
    return p.parent_path().string();
}

bool is_path_within(const std::string& child_path, const std::string& parent_path) {
    try {
        std::filesystem::path child = std::filesystem::weakly_canonical(child_path);
        std::filesystem::path parent = std::filesystem::weakly_canonical(parent_path);

        // Check if child starts with parent
        auto child_it = child.begin();
        auto parent_it = parent.begin();

        for (; parent_it != parent.end(); ++parent_it, ++child_it) {
            if (child_it == child.end() || *child_it != *parent_it) {
                return false;
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

std::wstring utf8_to_wide(const std::string& utf8) {
#ifdef _WIN32
    if (utf8.empty()) return L"";
    int size = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
        static_cast<int>(utf8.size()), nullptr, 0);
    if (size <= 0) return L"";
    std::wstring result(size, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
        static_cast<int>(utf8.size()), &result[0], size);
    return result;
#else
    // Fallback for non-Windows (basic ASCII conversion)
    return std::wstring(utf8.begin(), utf8.end());
#endif
}

std::string wide_to_utf8(const std::wstring& wide) {
#ifdef _WIN32
    if (wide.empty()) return "";
    int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
        static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0) return "";
    std::string result(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
        static_cast<int>(wide.size()), &result[0], size, nullptr, nullptr);
    return result;
#else
    return std::string(wide.begin(), wide.end());
#endif
}

std::string get_content_type(const std::string& extension) {
    std::string ext = to_lower(extension);
    if (ext == ".html" || ext == ".htm") return "text/html; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".js" || ext == ".mjs") return "application/javascript; charset=utf-8";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".gif") return "image/gif";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".ico") return "image/x-icon";
    if (ext == ".woff") return "font/woff";
    if (ext == ".woff2") return "font/woff2";
    if (ext == ".ttf") return "font/ttf";
    if (ext == ".otf") return "font/otf";
    if (ext == ".webp") return "image/webp";
    if (ext == ".mp4") return "video/mp4";
    if (ext == ".webm") return "video/webm";
    if (ext == ".mp3") return "audio/mpeg";
    if (ext == ".wav") return "audio/wav";
    if (ext == ".pdf") return "application/pdf";
    if (ext == ".xml") return "application/xml";
    if (ext == ".txt") return "text/plain; charset=utf-8";
    if (ext == ".wasm") return "application/wasm";
    return "application/octet-stream";
}

std::string json_escape(const std::string& str) {
    std::string result;
    result.reserve(str.size() + 16);
    for (char c : str) {
        switch (c) {
            case '"':  result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", static_cast<int>(c));
                    result += buf;
                } else {
                    result += c;
                }
                break;
        }
    }
    return result;
}

// Base64 Implementation
static const std::string base64_chars =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    "abcdefghijklmnopqrstuvwxyz"
    "0123456789+/";

std::string base64_encode(const std::vector<unsigned char>& data) {
    std::string res;
    int i = 0, j = 0;
    unsigned char char_array_3[3], char_array_4[4];

    for (auto byte : data) {
        char_array_3[i++] = byte;
        if (i == 3) {
            char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
            char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
            char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
            char_array_4[3] = char_array_3[2] & 0x3f;
            for (i = 0; i < 4; i++) res += base64_chars[char_array_4[i]];
            i = 0;
        }
    }

    if (i) {
        for (j = i; j < 3; j++) char_array_3[j] = '\0';
        char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
        char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
        char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
        for (j = 0; j < i + 1; j++) res += base64_chars[char_array_4[j]];
        while (i++ < 3) res += '=';
    }
    return res;
}

std::vector<unsigned char> base64_decode(const std::string& encoded) {
    int in_len = static_cast<int>(encoded.size());
    int i = 0, j = 0, in_ = 0;
    unsigned char char_array_4[4], char_array_3[3];
    std::vector<unsigned char> res;

    while (in_len-- && encoded[in_] != '=' && (std::isalnum(encoded[in_]) || (encoded[in_] == '+') || (encoded[in_] == '/'))) {
        char_array_4[i++] = encoded[in_]; in_++;
        if (i == 4) {
            for (i = 0; i < 4; i++) char_array_4[i] = static_cast<unsigned char>(base64_chars.find(char_array_4[i]));
            char_array_3[0] = (char_array_4[0] << 2) + ((char_array_4[1] & 0x30) >> 4);
            char_array_3[1] = ((char_array_4[1] & 0xf) << 4) + ((char_array_4[2] & 0x3c) >> 2);
            char_array_3[2] = ((char_array_4[2] & 0x3) << 6) + char_array_4[3];
            for (i = 0; i < 3; i++) res.push_back(char_array_3[i]);
            i = 0;
        }
    }

    if (i) {
        for (j = i; j < 4; j++) char_array_4[j] = 0;
        for (j = 0; j < 4; j++) char_array_4[j] = static_cast<unsigned char>(base64_chars.find(char_array_4[j]));
        char_array_3[0] = (char_array_4[0] << 2) + ((char_array_4[1] & 0x30) >> 4);
        char_array_3[1] = ((char_array_4[1] & 0xf) << 4) + ((char_array_4[2] & 0x3c) >> 2);
        for (j = 0; j < i - 1; j++) res.push_back(char_array_3[j]);
    }
    return res;
}

#ifdef _WIN32
static std::vector<unsigned char> hash_sha256(const std::string& input) {
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    std::vector<unsigned char> hash(32);
    if (NT_SUCCESS(BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0))) {
        BCryptHash(hAlg, nullptr, 0, (PUCHAR)input.c_str(), (ULONG)input.size(), hash.data(), 32);
        BCryptCloseAlgorithmProvider(hAlg, 0);
    }
    return hash;
}

std::string encrypt_aes256(const std::string& plain_text, const std::string& key_str) {
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_KEY_HANDLE hKey = nullptr;
    std::string result;

    if (!NT_SUCCESS(BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_AES_ALGORITHM, nullptr, 0))) return "";
    if (!NT_SUCCESS(BCryptSetProperty(hAlg, BCRYPT_CHAINING_MODE, (PBYTE)BCRYPT_CHAIN_MODE_CBC, sizeof(BCRYPT_CHAIN_MODE_CBC), 0))) {
        BCryptCloseAlgorithmProvider(hAlg, 0); return "";
    }

    auto key = hash_sha256(key_str);
    if (!NT_SUCCESS(BCryptGenerateSymmetricKey(hAlg, &hKey, nullptr, 0, key.data(), (ULONG)key.size(), 0))) {
        BCryptCloseAlgorithmProvider(hAlg, 0); return "";
    }

    DWORD cbData = 0, cbBuf = 0;
    BCryptEncrypt(hKey, (PUCHAR)plain_text.c_str(), (ULONG)plain_text.size(), nullptr, nullptr, 0, nullptr, 0, &cbBuf, BCRYPT_BLOCK_PADDING);
    
    std::vector<unsigned char> cipher(cbBuf);
    if (NT_SUCCESS(BCryptEncrypt(hKey, (PUCHAR)plain_text.c_str(), (ULONG)plain_text.size(), nullptr, nullptr, 0, cipher.data(), cbBuf, &cbData, BCRYPT_BLOCK_PADDING))) {
        result = base64_encode(cipher);
    }

    BCryptDestroyKey(hKey);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    return result;
}

std::string decrypt_aes256(const std::string& encrypted_base64, const std::string& key_str) {
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_KEY_HANDLE hKey = nullptr;
    std::string result;

    if (!NT_SUCCESS(BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_AES_ALGORITHM, nullptr, 0))) return "";
    if (!NT_SUCCESS(BCryptSetProperty(hAlg, BCRYPT_CHAINING_MODE, (PBYTE)BCRYPT_CHAIN_MODE_CBC, sizeof(BCRYPT_CHAIN_MODE_CBC), 0))) {
        BCryptCloseAlgorithmProvider(hAlg, 0); return "";
    }

    auto key = hash_sha256(key_str);
    if (!NT_SUCCESS(BCryptGenerateSymmetricKey(hAlg, &hKey, nullptr, 0, key.data(), (ULONG)key.size(), 0))) {
        BCryptCloseAlgorithmProvider(hAlg, 0); return "";
    }

    auto cipher = base64_decode(encrypted_base64);
    if (cipher.empty()) {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return "";
    }

    DWORD cbData = 0, cbBuf = 0;
    BCryptDecrypt(hKey, cipher.data(), (ULONG)cipher.size(), nullptr, nullptr, 0, nullptr, 0, &cbBuf, BCRYPT_BLOCK_PADDING);

    std::vector<unsigned char> plain(cbBuf);
    if (NT_SUCCESS(BCryptDecrypt(hKey, cipher.data(), (ULONG)cipher.size(), nullptr, nullptr, 0, plain.data(), cbBuf, &cbData, BCRYPT_BLOCK_PADDING))) {
        result = std::string((char*)plain.data(), cbData);
    }

    BCryptDestroyKey(hKey);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    return result;
}
#else
std::string encrypt_aes256(const std::string& p, const std::string& k) { return ""; }
std::string decrypt_aes256(const std::string& e, const std::string& k) { return ""; }
#endif

#ifdef _WIN32
static std::string color_to_hex(DWORD color) {
    char buf[8];
    // Windows stores color as 0xABGR or 0x00BBGGRR, but Registry usually has 0xAABBGGRR
    // We want #RRGGBB
    snprintf(buf, sizeof(buf), "#%02x%02x%02x",
        GetRValue(color),
        GetGValue(color),
        GetBValue(color));
    return std::string(buf);
}

SystemAppearance get_system_appearance() {
    SystemAppearance appearance = { false, "#0078d7" }; // Default Windows Blue

    HKEY hKey;
    // Dark Mode detection
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD value = 1;
        DWORD size = sizeof(value);
        if (RegQueryValueExA(hKey, "AppsUseLightTheme", nullptr, nullptr, (LPBYTE)&value, &size) == ERROR_SUCCESS) {
            appearance.isDarkMode = (value == 0);
        }
        RegCloseKey(hKey);
    }

    // Accent Color detection
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\DWM", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD color = 0;
        DWORD size = sizeof(color);
        if (RegQueryValueExA(hKey, "AccentColor", nullptr, nullptr, (LPBYTE)&color, &size) == ERROR_SUCCESS) {
            appearance.accentColor = color_to_hex(color);
        }
        RegCloseKey(hKey);
    }

    return appearance;
}
#else
SystemAppearance get_system_appearance() {
    return { false, "#0078d7" }; // Fallback
}
#endif

} // namespace helpers
} // namespace graft
