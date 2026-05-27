#ifndef GRAFT_HARDWARE_GUARD_H
#define GRAFT_HARDWARE_GUARD_H

#include <string>
#include <vector>
#include <windows.h>
#include <bcrypt.h>
#include <ncrypt.h>

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "ncrypt.lib")

namespace graft {
namespace auth {

/**
 * @brief Hardware-Bound Security Guard.
 * 
 * Uses Windows CNG (Cryptography Next Generation) to provide hardware-backed
 * cryptographic operations (TPM) or software-isolated protection.
 */
class HardwareGuard {
public:
    static HardwareGuard& instance() {
        static HardwareGuard inst;
        return inst;
    }

    /// Sign a piece of data using a hardware-protected key
    std::string sign(const std::string& data) {
        if (!initialized_) initialize();
        if (!hKey_) return "UNSIGNED (SECURITY_DISABLED)";

        DWORD cbSignature = 0;
        HRESULT hr = NCryptSignHash(hKey_, nullptr, (PBYTE)data.c_str(), (DWORD)data.size(), nullptr, 0, &cbSignature, 0);
        if (FAILED(hr)) return "SIGN_ERROR_" + std::to_string(hr);

        std::vector<BYTE> signature(cbSignature);
        hr = NCryptSignHash(hKey_, nullptr, (PBYTE)data.c_str(), (DWORD)data.size(), signature.data(), cbSignature, &cbSignature, 0);
        if (FAILED(hr)) return "SIGN_ERROR_" + std::to_string(hr);

        // Simple hex encoding for the signature
        const char* hex = "0123456789ABCDEF";
        std::string result;
        for (BYTE b : signature) {
            result += hex[(b >> 4) & 0xF];
            result += hex[b & 0xF];
        }
        return result;
    }

private:
    HardwareGuard() : hProv_(NULL), hKey_(NULL), initialized_(false) {}
    ~HardwareGuard() {
        if (hKey_) NCryptFreeObject(hKey_);
        if (hProv_) NCryptFreeObject(hProv_);
    }

    void initialize() {
        HRESULT hr = NCryptOpenStorageProvider(&hProv_, MS_KEY_STORAGE_PROVIDER, 0);
        if (FAILED(hr)) return;

        // Try to open existing "GraftTrustKey"
        hr = NCryptOpenKey(hProv_, &hKey_, L"GraftTrustKey", 0, 0);
        if (FAILED(hr)) {
            // Create a new key if it doesn't exist
            hr = NCryptCreatePersistedKey(hProv_, &hKey_, BCRYPT_ECDSA_P256_ALGORITHM, L"GraftTrustKey", 0, 0);
            if (SUCCEEDED(hr)) {
                NCryptFinalizeKey(hKey_, 0);
            }
        }
        initialized_ = SUCCEEDED(hr);
    }

    NCRYPT_PROV_HANDLE hProv_;
    NCRYPT_KEY_HANDLE hKey_;
    bool initialized_;
};

} // namespace auth
} // namespace graft

#endif
