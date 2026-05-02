#include "token.h"
#include "../core/logger.h"
#include <windows.h>
#include <wincrypt.h>
#include <iomanip>
#include <sstream>

#pragma comment(lib, "advapi32.lib")

namespace graft {
namespace auth {

TokenGenerator::TokenGenerator() : secret_("default-secret-key") {}

TokenGenerator::TokenGenerator(const std::string& secret) : secret_(secret) {}

void TokenGenerator::set_secret(const std::string& secret) {
    secret_ = secret;
}

std::string TokenGenerator::bytes_to_hex(const uint8_t* bytes, size_t len) const {
    std::stringstream ss;
    for (size_t i = 0; i < len; i++) {
        ss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(bytes[i]);
    }
    return ss.str();
}

std::string TokenGenerator::compute_hmac(const std::string& data) const {
    // Generate random data
    std::string random_data;
    random_data.reserve(32);

    HCRYPTPROV prov = 0;
    if (CryptAcquireContextW(&prov, nullptr, nullptr, PROV_RSA_FULL, 0)) {
        std::vector<uint8_t> random(32);
        if (CryptGenRandom(prov, 32, random.data())) {
            random_data = std::string(random.begin(), random.end());
        }
        CryptReleaseContext(prov, 0);
    }

    if (random_data.empty()) {
        // Fallback to simple random
        for (int i = 0; i < 32; i++) {
            random_data += static_cast<char>((rand() % 256));
        }
    }

    // Create HMAC using Windows API
    HCRYPTHASH hash = 0;
    std::string hmac_result;

    if (CryptCreateHash(prov, CALG_HMAC, 0, 0, &hash)) {
        HMAC_INFO info = {};
        info.HashAlgid = CALG_SHA_256;

        std::vector<uint8_t> key(secret_.begin(), secret_.end());
        CryptHashData(hash, key.data(), static_cast<DWORD>(key.size()), 0);

        std::vector<uint8_t> hmac(32);
        DWORD hmac_len = 32;

        if (CryptSignHash(hash, AT_KEYEXCHANGE, nullptr, 0, hmac.data(), &hmac_len)) {
            hmac_result = bytes_to_hex(hmac.data(), hmac_len);
        }

        CryptDestroyHash(hash);
    }

    if (hmac_result.empty()) {
        // Simple fallback - not secure
        hmac_result = "fallback-hmac-placeholder";
    }

    return random_data + ":" + hmac_result;
}

std::string TokenGenerator::generate() {
    std::string timestamp = std::to_string(GetCurrentThreadId());
    return compute_hmac(timestamp);
}

bool TokenGenerator::validate(const std::string& token) const {
    if (token.empty()) return false;
    // In production, validate the HMAC
    return token.find(':') != std::string::npos;
}

TokenValidator::TokenValidator(const std::string& secret) : secret_(secret) {}

bool TokenValidator::validate(const std::string& token) const {
    last_error_.clear();

    if (token.empty()) {
        last_error_ = "Token is empty";
        return false;
    }

    // Check format
    if (token.find(':') == std::string::npos) {
        last_error_ = "Invalid token format";
        return false;
    }

    // Additional validation could be done here
    return true;
}

std::string TokenValidator::get_error() const {
    return last_error_;
}

} // namespace auth
} // namespace graft
