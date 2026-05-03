#include "token.h"
#include "../core/logger.h"
#include <windows.h>
#include <bcrypt.h>
#include <iomanip>
#include <sstream>
#include <random>
#include <chrono>

#pragma comment(lib, "bcrypt.lib")

namespace graft {
namespace auth {

TokenGenerator::TokenGenerator() : secret_("") {}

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

std::string TokenGenerator::generate() {
    // Generate 32 bytes of cryptographically secure random data
    uint8_t random_bytes[32] = {};
    NTSTATUS status = BCryptGenRandom(nullptr, random_bytes, sizeof(random_bytes),
        BCRYPT_USE_SYSTEM_PREFERRED_RNG);

    if (status != 0) {
        // Fallback: use a combination of sources for entropy
        GRAFT_LOG_WARN("BCryptGenRandom failed, using fallback token generation");
        std::random_device rd;
        std::mt19937_64 gen(rd());
        std::uniform_int_distribution<int> dis(0, 255);
        for (int i = 0; i < 32; i++) {
            random_bytes[i] = static_cast<uint8_t>(dis(gen));
        }
    }

    return bytes_to_hex(random_bytes, sizeof(random_bytes));
}

std::string TokenGenerator::compute_hmac(const std::string& data) const {
    // Use BCrypt for HMAC-SHA256
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    NTSTATUS status;

    status = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr,
        BCRYPT_ALG_HANDLE_HMAC_FLAG);
    if (status != 0) {
        GRAFT_LOG_ERROR("BCryptOpenAlgorithmProvider failed");
        return "";
    }

    DWORD hash_length = 0;
    DWORD result_length = 0;
    BCryptGetProperty(alg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hash_length),
        sizeof(hash_length), &result_length, 0);

    const uint8_t* key = reinterpret_cast<const uint8_t*>(secret_.c_str());
    DWORD key_len = static_cast<DWORD>(secret_.size());

    status = BCryptCreateHash(alg, &hash, nullptr, 0,
        const_cast<PUCHAR>(key), key_len, 0);
    if (status != 0) {
        BCryptCloseAlgorithmProvider(alg, 0);
        return "";
    }

    status = BCryptHashData(hash,
        reinterpret_cast<PUCHAR>(const_cast<char*>(data.c_str())),
        static_cast<ULONG>(data.size()), 0);
    if (status != 0) {
        BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(alg, 0);
        return "";
    }

    std::vector<uint8_t> hash_output(hash_length);
    status = BCryptFinishHash(hash, hash_output.data(), hash_length, 0);

    BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);

    if (status != 0) return "";
    return bytes_to_hex(hash_output.data(), hash_output.size());
}

bool TokenGenerator::validate(const std::string& token) const {
    // Validate token is a 64-character hex string
    if (token.size() != 64) return false;
    for (char c : token) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
            return false;
        }
    }
    return true;
}

TokenValidator::TokenValidator(const std::string& secret) : secret_(secret) {}

bool TokenValidator::validate(const std::string& token) const {
    last_error_.clear();

    if (token.empty()) {
        last_error_ = "Token is empty";
        return false;
    }

    if (token.size() != 64) {
        last_error_ = "Invalid token length";
        return false;
    }

    for (char c : token) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
            last_error_ = "Invalid token format";
            return false;
        }
    }

    return true;
}

std::string TokenValidator::get_error() const {
    return last_error_;
}

} // namespace auth
} // namespace graft
