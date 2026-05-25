#ifndef GRAFT_SHARED_MEMORY_H
#define GRAFT_SHARED_MEMORY_H

#include <string>
#include <vector>
#include <cstdint>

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
    uint32_t size() const { return size_; }
    const std::string& name() const { return name_; }

    static std::string generate_name();

private:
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
