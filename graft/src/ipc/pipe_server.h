#ifndef GRAFT_PIPE_SERVER_H
#define GRAFT_PIPE_SERVER_H

#include "ipc_server.h"
#include <windows.h>
#include <string>
#include <functional>
#include <memory>
#include <vector>

namespace graft {
namespace ipc {

class NamedPipeServer : public IPCServer {
public:
    NamedPipeServer(const std::string& pipe_name);
    ~NamedPipeServer();

    void start() override;
    void stop() override;
    void set_handler(MessageHandler handler) override;

    static std::string generate_pipe_name(DWORD pid);

private:
    void accept_loop();
    void handle_client(HANDLE pipe);

    std::string pipe_name_;
    HANDLE stop_event_;
    HANDLE accept_thread_;
    MessageHandler handler_;
    bool running_;
    // Note: server_pipe_ removed — each client gets its own pipe handle
    //       as a local variable in accept_loop() to prevent data races
};

} // namespace ipc
} // namespace graft

#endif
