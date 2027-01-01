#include "object_store.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <miniz.h>

#ifdef _WIN32
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
  #include <bcrypt.h>
  #pragma comment(lib, "bcrypt.lib")
#endif

namespace graft {
namespace vcs {

namespace {

constexpr char kObjectMagic[5] = {'G', 'V', 'C', 'S', '1'};
constexpr size_t kObjectHeaderSize = sizeof(kObjectMagic) + sizeof(uint64_t);

std::atomic<uint64_t> g_tmp_counter{0};

void set_error(std::string* err, const std::string& msg) {
    if (err) *err = msg;
}

void write_u64_le(uint8_t* dst, uint64_t value) {
    for (int i = 0; i < 8; ++i) {
        dst[i] = static_cast<uint8_t>((value >> (i * 8)) & 0xFFU);
    }
}

uint64_t read_u64_le(const uint8_t* src) {
    uint64_t value = 0;
    for (int i = 0; i < 8; ++i) {
        value |= (static_cast<uint64_t>(src[i]) << (i * 8));
    }
    return value;
}

bool atomic_replace(const std::filesystem::path& tmp_path,
                    const std::filesystem::path& dest_path,
                    std::string* err) {
#ifdef _WIN32
    if (!MoveFileExW(tmp_path.c_str(),
                     dest_path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        set_error(err, "MoveFileExW failed with error " + std::to_string(GetLastError()));
        std::error_code ec;
        std::filesystem::remove(tmp_path, ec);
        return false;
    }
    return true;
#else
    std::error_code ec;
    std::filesystem::rename(tmp_path, dest_path, ec);
    if (ec) {
        set_error(err, "rename failed: " + ec.message());
        std::filesystem::remove(tmp_path, ec);
        return false;
    }
    return true;
#endif
}

std::string bytes_to_hex(const uint8_t* bytes, size_t len) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        out.push_back(kHex[(bytes[i] >> 4) & 0x0FU]);
        out.push_back(kHex[bytes[i] & 0x0FU]);
    }
    return out;
}

} // namespace

ObjectStore::ObjectStore(std::filesystem::path repo_root)
    : repo_root_(std::move(repo_root)),
      vcs_dir_(repo_root_ / ".graft-vcs"),
      objects_dir_(vcs_dir_ / "objects") {}

bool ObjectStore::init(std::string* err) {
    std::error_code ec;
    std::filesystem::create_directories(objects_dir_, ec);
    if (ec) {
        set_error(err, "Failed to create objects directory: " + ec.message());
        return false;
    }
    return true;
}

bool ObjectStore::is_valid_object_id(const std::string& hash) {
    if (hash.size() != 64) return false;
    return std::all_of(hash.begin(), hash.end(), [](unsigned char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    });
}

std::string ObjectStore::compute_sha256(const uint8_t* data, size_t size) {
#ifdef _WIN32
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) {
        return "";
    }

    std::array<uint8_t, 32> digest{};
    static const uint8_t kEmptyByte = 0;
    PUCHAR input_ptr = const_cast<PUCHAR>(size > 0 ? data : &kEmptyByte);
    NTSTATUS status = BCryptHash(
        hAlg,
        nullptr,
        0,
        input_ptr,
        static_cast<ULONG>(size),
        digest.data(),
        static_cast<ULONG>(digest.size())
    );
    BCryptCloseAlgorithmProvider(hAlg, 0);

    if (status != 0) {
        return "";
    }
    return bytes_to_hex(digest.data(), digest.size());
#else
    (void)data;
    (void)size;
    return "";
#endif
}

std::string ObjectStore::compute_sha256(const std::string& text) {
    return compute_sha256(reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

std::filesystem::path ObjectStore::object_path(const std::string& hash) const {
    if (!is_valid_object_id(hash)) return {};
    return objects_dir_ / hash.substr(0, 2) / hash.substr(2);
}

bool ObjectStore::exists(const std::string& hash) const {
    const auto path = object_path(hash);
    if (path.empty()) return false;
    std::error_code ec;
    return std::filesystem::is_regular_file(path, ec);
}

bool ObjectStore::put_blob(const std::vector<uint8_t>& raw,
                           std::string& out_hash,
                           std::string* err) {
    return put_blob(raw.data(), raw.size(), out_hash, err);
}

bool ObjectStore::put_blob(const uint8_t* data,
                           size_t size,
                           std::string& out_hash,
                           std::string* err) {
    if (size > kMaxBlobSizeBytes) {
        set_error(err, "Blob exceeds maximum allowed size (" + std::to_string(kMaxBlobSizeBytes) + " bytes)");
        return false;
    }

    const std::string hash = compute_sha256(data, size);
    if (!is_valid_object_id(hash)) {
        set_error(err, "SHA-256 hashing failed");
        return false;
    }

    out_hash = hash;
    const auto dest = object_path(hash);

    // Content-addressed deduplication: skip write if object already exists.
    std::error_code ec;
    if (std::filesystem::is_regular_file(dest, ec)) {
        return true;
    }

    const auto shard_dir = dest.parent_path();
    std::filesystem::create_directories(shard_dir, ec);
    if (ec) {
        set_error(err, "Failed to create object shard directory: " + ec.message());
        return false;
    }

    // Compress payload with zlib (miniz).
    mz_ulong compressed_bound = mz_compressBound(static_cast<mz_ulong>(size));
    std::vector<uint8_t> compressed(static_cast<size_t>(compressed_bound));
    mz_ulong compressed_len = compressed_bound;

    static const uint8_t kEmptyByte = 0;
    const unsigned char* src = (size > 0) ? data : &kEmptyByte;
    int zrc = mz_compress2(
        compressed.data(),
        &compressed_len,
        src,
        static_cast<mz_ulong>(size),
        MZ_DEFAULT_LEVEL
    );
    if (zrc != MZ_OK) {
        set_error(err, "zlib compression failed (code " + std::to_string(zrc) + ")");
        return false;
    }
    compressed.resize(static_cast<size_t>(compressed_len));

    uint8_t header[kObjectHeaderSize]{};
    std::memcpy(header, kObjectMagic, sizeof(kObjectMagic));
    write_u64_le(header + sizeof(kObjectMagic), static_cast<uint64_t>(size));

    const uint64_t nonce = g_tmp_counter.fetch_add(1, std::memory_order_relaxed);
    const auto tmp_path = shard_dir / (".tmp_" + hash.substr(2, 12) + "_" + std::to_string(nonce));

    {
        std::ofstream out(tmp_path, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            set_error(err, "Failed to open temporary object file for writing");
            return false;
        }
        out.write(reinterpret_cast<const char*>(header), static_cast<std::streamsize>(kObjectHeaderSize));
        if (!compressed.empty()) {
            out.write(reinterpret_cast<const char*>(compressed.data()), static_cast<std::streamsize>(compressed.size()));
        }
        out.flush();
        if (!out.good()) {
            set_error(err, "Failed to write compressed object data");
            out.close();
            std::filesystem::remove(tmp_path, ec);
            return false;
        }
    }

    return atomic_replace(tmp_path, dest, err);
}

bool ObjectStore::put_file(const std::filesystem::path& file_path,
                           std::string& out_hash,
                           uint64_t* out_size,
                           std::string* err) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(file_path, ec)) {
        set_error(err, "File does not exist or is not a regular file: " + file_path.string());
        return false;
    }

    const uint64_t file_size = std::filesystem::file_size(file_path, ec);
    if (ec) {
        set_error(err, "Failed to query file size: " + ec.message());
        return false;
    }
    if (file_size > kMaxBlobSizeBytes) {
        set_error(err, "File exceeds maximum allowed blob size");
        return false;
    }

    std::vector<uint8_t> raw(static_cast<size_t>(file_size));
    if (file_size > 0) {
        std::ifstream in(file_path, std::ios::binary);
        if (!in.is_open()) {
            set_error(err, "Failed to open file for reading: " + file_path.string());
            return false;
        }
        in.read(reinterpret_cast<char*>(raw.data()), static_cast<std::streamsize>(file_size));
        if (!in.good()) {
            set_error(err, "Failed to read file contents: " + file_path.string());
            return false;
        }
    }

    if (!put_blob(raw, out_hash, err)) {
        return false;
    }
    if (out_size) *out_size = file_size;
    return true;
}

bool ObjectStore::get_blob(const std::string& hash,
                           std::vector<uint8_t>& out_raw,
                           std::string* err) const {
    if (!is_valid_object_id(hash)) {
        set_error(err, "Invalid object id");
        return false;
    }

    const auto path = object_path(hash);
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in.is_open()) {
        set_error(err, "Object not found: " + hash);
        return false;
    }

    const std::streamoff total_size = in.tellg();
    if (total_size < static_cast<std::streamoff>(kObjectHeaderSize)) {
        set_error(err, "Corrupt object: truncated header");
        return false;
    }
    in.seekg(0, std::ios::beg);

    uint8_t header[kObjectHeaderSize]{};
    in.read(reinterpret_cast<char*>(header), static_cast<std::streamsize>(kObjectHeaderSize));
    if (!in.good()) {
        set_error(err, "Failed to read object header");
        return false;
    }

    if (std::memcmp(header, kObjectMagic, sizeof(kObjectMagic)) != 0) {
        set_error(err, "Corrupt object: invalid magic header");
        return false;
    }

    const uint64_t expected_size = read_u64_le(header + sizeof(kObjectMagic));
    if (expected_size > kMaxBlobSizeBytes) {
        set_error(err, "Corrupt object: declared size exceeds limit");
        return false;
    }

    const size_t compressed_size = static_cast<size_t>(total_size) - kObjectHeaderSize;
    std::vector<uint8_t> compressed(compressed_size);
    if (compressed_size > 0) {
        in.read(reinterpret_cast<char*>(compressed.data()), static_cast<std::streamsize>(compressed_size));
        if (!in.good()) {
            set_error(err, "Failed to read compressed object body");
            return false;
        }
    }

    out_raw.assign(static_cast<size_t>(expected_size), 0);
    mz_ulong dest_len = static_cast<mz_ulong>(expected_size);
    static uint8_t kDummyDest = 0;
    unsigned char* dst = (expected_size > 0) ? out_raw.data() : &kDummyDest;

    int zrc = mz_uncompress(dst, &dest_len, compressed.data(), static_cast<mz_ulong>(compressed_size));
    if (zrc != MZ_OK || static_cast<uint64_t>(dest_len) != expected_size) {
        out_raw.clear();
        set_error(err, "Corrupt object: zlib decompression failed (code " + std::to_string(zrc) + ")");
        return false;
    }

    // Verify content integrity against requested SHA-256 object id.
    const std::string actual_hash = compute_sha256(out_raw.data(), out_raw.size());
    if (actual_hash != hash) {
        out_raw.clear();
        set_error(err, "Corrupt object: SHA-256 mismatch (expected " + hash + ", got " + actual_hash + ")");
        return false;
    }

    return true;
}

} // namespace vcs
} // namespace graft
