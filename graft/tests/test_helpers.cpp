#include <iostream>
#include <vector>
#include <string>
#include <cassert>
#include "../src/core/helpers.h"

#define ASSERT_EQ(a, b) if ((a) != (b)) { \
    std::cerr << "Assertion failed: " << #a << " == " << #b << " (" << (a) << " != " << (b) << ")" << std::endl; \
    exit(1); \
}

#define TEST(name) void name()

TEST(test_split) {
    auto tokens = graft::helpers::split("a,b,c", ',');
    ASSERT_EQ(tokens.size(), 3);
    ASSERT_EQ(tokens[0], "a");
    ASSERT_EQ(tokens[1], "b");
    ASSERT_EQ(tokens[2], "c");
}

TEST(test_trim) {
    ASSERT_EQ(graft::helpers::trim("  hello  "), "hello");
    ASSERT_EQ(graft::helpers::trim("\tworld\n"), "world");
}

TEST(test_to_lower) {
    ASSERT_EQ(graft::helpers::to_lower("HeLLo"), "hello");
}

TEST(test_starts_with) {
    ASSERT_EQ(graft::helpers::starts_with("graft://app", "graft://"), true);
    ASSERT_EQ(graft::helpers::starts_with("graft://app", "http://"), false);
}

TEST(test_url_decode) {
    ASSERT_EQ(graft::helpers::url_decode("hello%20world"), "hello world");
    ASSERT_EQ(graft::helpers::url_decode("foo+bar"), "foo bar");
}

TEST(test_url_encode) {
    ASSERT_EQ(graft::helpers::url_encode("hello world"), "hello%20world");
    ASSERT_EQ(graft::helpers::url_encode("foo/bar?key=val"), "foo%2Fbar%3Fkey%3Dval");
}

TEST(test_normalize_path) {
    ASSERT_EQ(graft::helpers::normalize_path("a\\b\\..\\c"), "a/c");
    ASSERT_EQ(graft::helpers::normalize_path("a/./b"), "a/b");
}

TEST(test_base64_encode_decode) {
    std::string plain = "Hello Graft Framework!";
    std::vector<unsigned char> data(plain.begin(), plain.end());
    std::string encoded = graft::helpers::base64_encode(data);
    auto decoded = graft::helpers::base64_decode(encoded);
    std::string result(decoded.begin(), decoded.end());
    ASSERT_EQ(plain, result);
}

TEST(test_json_escape) {
    ASSERT_EQ(graft::helpers::json_escape("Hello\n\"World\"\\"), "Hello\\n\\\"World\\\"\\\\");
}

TEST(test_get_content_type) {
    ASSERT_EQ(graft::helpers::get_content_type(".html"), "text/html; charset=utf-8");
    ASSERT_EQ(graft::helpers::get_content_type(".json"), "application/json; charset=utf-8");
    ASSERT_EQ(graft::helpers::get_content_type(".wasm"), "application/wasm");
    ASSERT_EQ(graft::helpers::get_content_type(".png"), "image/png");
}

#ifdef _WIN32
#include <windows.h>
#include <wincrypt.h>
#pragma comment(lib, "crypt32.lib")

TEST(test_aes256_encryption) {
    std::string secret = "GraftUltraSecurePayload123";
    std::string key = "supersecretkey999";
    std::string enc = graft::helpers::encrypt_aes256(secret, key);
    ASSERT_EQ(enc.empty(), false);
    std::string dec = graft::helpers::decrypt_aes256(enc, key);
    ASSERT_EQ(secret, dec);
}

TEST(test_dpapi_encryption) {
    std::string payload = "DPAPISensitiveToken999";
    DATA_BLOB in_blob;
    in_blob.pbData = (BYTE*)payload.data();
    in_blob.cbData = (DWORD)payload.size();

    DATA_BLOB out_blob;
    BOOL res = CryptProtectData(&in_blob, L"Test", nullptr, nullptr, nullptr, 0, &out_blob);
    ASSERT_EQ(res != FALSE, true);

    std::vector<unsigned char> data(out_blob.pbData, out_blob.pbData + out_blob.cbData);
    LocalFree(out_blob.pbData);

    DATA_BLOB unprotect_in;
    unprotect_in.pbData = data.data();
    unprotect_in.cbData = (DWORD)data.size();

    DATA_BLOB unprotect_out;
    BOOL unprotect_res = CryptUnprotectData(&unprotect_in, nullptr, nullptr, nullptr, nullptr, 0, &unprotect_out);
    ASSERT_EQ(unprotect_res != FALSE, true);

    std::string decrypted((char*)unprotect_out.pbData, unprotect_out.cbData);
    LocalFree(unprotect_out.pbData);

    ASSERT_EQ(decrypted, payload);
}
#endif

int main() {
    std::cout << "Running tests..." << std::endl;
    
    test_split();
    test_trim();
    test_to_lower();
    test_starts_with();
    test_url_decode();
    test_url_encode();
    test_normalize_path();
    test_base64_encode_decode();
    test_json_escape();
    test_get_content_type();
#ifdef _WIN32
    test_aes256_encryption();
    test_dpapi_encryption();
#endif
    
    std::cout << "All tests passed!" << std::endl;
    return 0;
}
