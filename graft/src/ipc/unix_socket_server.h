#ifndef GRAFT_UNIX_SOCKET_SERVER_H
#define GRAFT_UNIX_SOCKET_SERVER_H

#include "ipc_server.h"
#include <string>
#include <thread>
#include <atomic>

namespace graft {
namespace ipc {

class UnixDomainSocketServer : public IPCServer {
public:
    UnixDomainSocketServer(const std::string& socket_path);
    ~UnixDomainSocketServer();

    void start() override;
    void stop() override;
    void set_handler(MessageHandler handler) override;

private:
    void accept_loop();
    void handle_client(int client_fd);

    std::string socket_path_;
    int server_fd_ = -1;
    std::thread accept_thread_;
    std::atomic<bool> running_{false};
    MessageHandler handler_;
};

} // namespace ipc
} // namespace graft

#endif
