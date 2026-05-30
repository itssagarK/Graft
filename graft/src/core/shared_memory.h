#ifndef GRAFT_SHARED_MEMORY_H
#define GRAFT_SHARED_MEMORY_H

#include <string>
#include <vector>
#include <cstdint>
#include <atomic>

#ifdef _WIN32
#include <windows.h>
#endif

namespace graft {

class SharedMemory {
public:
    SharedMemory(const std::string& name, uint32_t size);
    ~SharedMemory();

    bool create();
    bool open();
    void close();

    void* data() { return data_; }
    const void* data() const { return data_; }
    uint32_t size() const { return size_; }
    const std::string& name() const { return name_; }

    void write(const void* src, uint32_t length, uint32_t offset = 0) {
        if (!data_ || offset + length > size_) return;
        memcpy(static_cast<uint8_t*>(data_) + offset, src, length);
    }

    static std::string generate_name();

    struct Stats {
        uint32_t active_count;
        uint64_t total_size;
    };
    static Stats get_stats();

private:
    static std::atomic<uint32_t> g_active_count;
    static std::atomic<uint64_t> g_total_size;
    std::string name_;
    uint32_t size_;
    void* data_ = nullptr;

#ifdef _WIN32
    HANDLE handle_ = NULL;
#else
    int fd_ = -1;
#endif
};

} // namespace graft

#endif // GRAFT_SHARED_MEMORY_H
