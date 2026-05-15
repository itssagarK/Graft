#include "unix_socket_server.h"
#include "message.h"
#include "../core/logger.h"

#ifndef _WIN32
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <fcntl.h>
#include <vector>

namespace graft {
namespace ipc {

UnixDomainSocketServer::UnixDomainSocketServer(const std::string& socket_path)
    : socket_path_(socket_path) {
}

UnixDomainSocketServer::~UnixDomainSocketServer() {
    stop();
}

void UnixDomainSocketServer::start() {
    if (running_) return;

    server_fd_ = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd_ == -1) {
        GLOG_ERROR("Failed to create unix socket");
        return;
    }

    // Set non-blocking
    int flags = fcntl(server_fd_, F_GETFL, 0);
    fcntl(server_fd_, F_SETFL, flags | O_NONBLOCK);

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socket_path_.c_str(), sizeof(addr.sun_path) - 1);

    unlink(socket_path_.c_str());

    if (bind(server_fd_, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        GLOG_ERROR("Failed to bind unix socket: " + socket_path_);
        close(server_fd_);
        server_fd_ = -1;
        return;
    }

    if (listen(server_fd_, 5) == -1) {
        GLOG_ERROR("Failed to listen on unix socket");
        close(server_fd_);
        server_fd_ = -1;
        return;
    }

    running_ = true;
    accept_thread_ = std::thread(&UnixDomainSocketServer::accept_loop, this);
}

void UnixDomainSocketServer::stop() {
    if (!running_) return;
    running_ = false;

    if (accept_thread_.joinable()) {
        accept_thread_.join();
    }

    if (server_fd_ != -1) {
        close(server_fd_);
        server_fd_ = -1;
    }

    unlink(socket_path_.c_str());
}

void UnixDomainSocketServer::set_handler(MessageHandler handler) {
    handler_ = handler;
}

void UnixDomainSocketServer::accept_loop() {
    while (running_) {
        struct sockaddr_un client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_fd = accept(server_fd_, (struct sockaddr*)&client_addr, &client_len);

        if (client_fd == -1) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        std::thread(&UnixDomainSocketServer::handle_client, this, client_fd).detach();
    }
}

void UnixDomainSocketServer::handle_client(int client_fd) {
    std::vector<uint8_t> buffer(65536);
    
    while (running_) {
        ssize_t bytes_read = read(client_fd, buffer.data(), buffer.size());
        if (bytes_read <= 0) break;

        if (bytes_read >= 4 && handler_) {
            std::string request = unframe_message(buffer.data(), bytes_read);
            if (!request.empty()) {
                std::string response = handler_(request);
                std::vector<uint8_t> framed = frame_message(response);
                write(client_fd, framed.data(), framed.size());
            }
        }
    }

    close(client_fd);
}

} // namespace ipc
} // namespace graft

#endif
