#include "shm_writer.h"

#include <limits>
#include <vector>

namespace graft {
namespace vcs {

ShmWriter::~ShmWriter() {
    clear();
}

bool ShmWriter::write_payload(const void* data,
                              size_t byte_length,
                              uint32_t format,
                              ShmDescriptor& out_desc,
                              std::string* err) {
    if (byte_length > static_cast<size_t>((std::numeric_limits<uint32_t>::max)())) {
        if (err) *err = "Payload exceeds 32-bit SharedMemory mapping limit";
        return false;
    }

    // Opportunistically reclaim stale buffers so long-lived sessions don't leak.
    sweep_expired(std::chrono::seconds(30));

    const uint32_t alloc_size = byte_length > 0 ? static_cast<uint32_t>(byte_length) : 1U;
    const std::string name = graft::SharedMemory::generate_name();

    auto shm = std::make_unique<graft::SharedMemory>(name, alloc_size);
    if (!shm->create()) {
        if (err) *err = "Failed to create SharedMemory segment: " + name;
        return false;
    }

    if (byte_length > 0 && data) {
        shm->write(data, static_cast<uint32_t>(byte_length), 0);
    }

    const uint32_t seq = next_seq_.fetch_add(1, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_.emplace(name, Entry{std::move(shm), std::chrono::steady_clock::now()});
    }

    out_desc.shm_name = name;
    out_desc.byte_length = static_cast<uint64_t>(byte_length);
    out_desc.format = format;
    out_desc.seq_id = seq;
    return true;
}

bool ShmWriter::release(const std::string& shm_name) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = entries_.find(shm_name);
    if (it == entries_.end()) return false;
    entries_.erase(it);
    return true;
}

size_t ShmWriter::sweep_expired(std::chrono::seconds max_age) {
    const auto now = std::chrono::steady_clock::now();
    std::vector<std::string> expired;

    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [name, entry] : entries_) {
        if (now - entry.created_at >= max_age) {
            expired.push_back(name);
        }
    }
    for (const auto& name : expired) {
        entries_.erase(name);
    }
    return expired.size();
}

void ShmWriter::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.clear();
}

size_t ShmWriter::active_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_.size();
}

} // namespace vcs
} // namespace graft
