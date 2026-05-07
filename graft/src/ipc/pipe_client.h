#ifndef GRAFT_IPC_PIPE_CLIENT_H
#define GRAFT_IPC_PIPE_CLIENT_H

#include <string>
#include <functional>
#include <windows.h>
#include <atomic>
#include <thread>

namespace graft {
namespace ipc {

/**
 * @brief Simple Named Pipe client for plugin-host communication.
 */
class PipeClient {
public:
    PipeClient(const std::string& pipe_name);
    ~PipeClient();

    bool connect(int timeout_ms = 5000);
    bool send_message(const std::string& msg);
    std::string receive_message();

    void close();

private:
    std::string pipe_name_;
    HANDLE pipe_handle_ = INVALID_HANDLE_VALUE;
};

} // namespace ipc
} // namespace graft

#endif
