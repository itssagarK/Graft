#ifndef GRAFT_MESSAGE_H
#define GRAFT_MESSAGE_H

#include <string>
#include <vector>
#include <cstdint>

namespace graft {
namespace ipc {

struct SharedBuffer {
    std::string name;
    uint32_t size;
};

struct Message {
    uint32_t id;
    std::string token;
    std::string method;
    std::string args;
    std::string window_id;
    std::vector<SharedBuffer> buffers; // References to shared memory buffers

    std::string to_json() const;
    static Message parse(const std::string& json);
};

struct Response {
    uint32_t id;
    bool ok;
    std::string data;
    std::string error;
    std::vector<SharedBuffer> buffers; // References to shared memory buffers for response

    std::string to_json() const;
};

// Frame/unframe messages with length prefix
std::vector<uint8_t> frame_message(const std::string& json);
std::string unframe_message(const std::uint8_t* data, std::size_t size);

} // namespace ipc
} // namespace graft

#endif // GRAFT_MESSAGE_H
