#include "shared_memory.h"
#include <random>
#include <sstream>
#include <iomanip>
#include <atomic>

#ifndef _WIN32
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace graft {

std::atomic<uint32_t> SharedMemory::g_active_count{0};
std::atomic<uint64_t> SharedMemory::g_total_size{0};

SharedMemory::SharedMemory(const std::string& name, uint32_t size)
    : name_(name), size_(size) {
    g_active_count++;
    g_total_size += size_;
}

SharedMemory::~SharedMemory() {
    close();
    g_active_count--;
    g_total_size -= size_;
}

SharedMemory::Stats SharedMemory::get_stats() {
    return { g_active_count.load(), g_total_size.load() };
}

bool SharedMemory::create() {
#ifdef _WIN32
    handle_ = CreateFileMappingA(
        INVALID_HANDLE_VALUE,
        nullptr,
        PAGE_READWRITE,
        0,
        size_,
        name_.c_str()
    );
    if (!handle_) return false;
    data_ = MapViewOfFile(handle_, FILE_MAP_ALL_ACCESS, 0, 0, size_);
    return data_ != nullptr;
#else
    fd_ = shm_open(name_.c_str(), O_CREAT | O_RDWR, 0666);
    if (fd_ == -1) return false;
    ftruncate(fd_, size_);
    data_ = mmap(nullptr, size_, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
    return data_ != MAP_FAILED;
#endif
}

bool SharedMemory::open() {
#ifdef _WIN32
    handle_ = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name_.c_str());
    if (!handle_) return false;
    data_ = MapViewOfFile(handle_, FILE_MAP_ALL_ACCESS, 0, 0, size_);
    return data_ != nullptr;
#else
    fd_ = shm_open(name_.c_str(), O_RDWR, 0666);
    if (fd_ == -1) return false;
    data_ = mmap(nullptr, size_, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
    return data_ != MAP_FAILED;
#endif
}

void SharedMemory::close() {
#ifdef _WIN32
    if (data_) UnmapViewOfFile(data_);
    if (handle_) CloseHandle(handle_);
    data_ = nullptr;
    handle_ = NULL;
#else
    if (data_ && data_ != MAP_FAILED) munmap(data_, size_);
    if (fd_ != -1) ::close(fd_);
    shm_unlink(name_.c_str());
    data_ = nullptr;
    fd_ = -1;
#endif
}

std::string SharedMemory::generate_name() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_int_distribution<> dis(0, 15);
    const char* hex = "0123456789abcdef";
    std::string name = "graft_shm_";
    for (int i = 0; i < 16; ++i) name += hex[dis(gen)];
    return name;
}

} // namespace graft
