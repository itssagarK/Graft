#ifndef GRAFT_VCS_SHM_WRITER_H
#define GRAFT_VCS_SHM_WRITER_H

#include "core/shared_memory.h"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace graft {
namespace vcs {

constexpr uint32_t kShmFormatJsonTree    = 1;
constexpr uint32_t kShmFormatUnifiedDiff = 2;
constexpr uint32_t kShmFormatBinary      = 3;

struct ShmDescriptor {
    std::string shm_name;
    uint64_t    byte_length = 0;
    uint32_t    format      = kShmFormatUnifiedDiff;
    uint32_t    seq_id      = 0;
};

/**
 * Owns named SharedMemory segments produced by graft-vcs until the host/UI
 * calls release() or a TTL sweep expires abandoned segments.
 */
class ShmWriter {
public:
    ShmWriter() = default;
    ~ShmWriter();

    ShmWriter(const ShmWriter&) = delete;
    ShmWriter& operator=(const ShmWriter&) = delete;

    bool write_payload(const void* data,
                       size_t byte_length,
                       uint32_t format,
                       ShmDescriptor& out_desc,
                       std::string* err = nullptr);

    bool release(const std::string& shm_name);
    size_t sweep_expired(std::chrono::seconds max_age = std::chrono::seconds(30));
    void clear();
    size_t active_count() const;

private:
    struct Entry {
        std::unique_ptr<graft::SharedMemory> shm;
        std::chrono::steady_clock::time_point created_at;
    };

    mutable std::mutex mutex_;
    std::unordered_map<std::string, Entry> entries_;
    std::atomic<uint32_t> next_seq_{1};
};

} // namespace vcs
} // namespace graft

#endif // GRAFT_VCS_SHM_WRITER_H
