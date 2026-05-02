#ifndef GRAFT_PIPE_SERVER_H
#define GRAFT_PIPE_SERVER_H

#include <windows.h>
#include <string>
#include <functional>
#include <memory>
#include <vector>

namespace graft {
namespace ipc {

class PipeServer {
public:
    using MessageHandler = std::function<std::string(const std::string&)>;

    PipeServer(const std::string& pipe_name);
    ~PipeServer();

    void start();
    void stop();
    void set_handler(MessageHandler handler);

    static std::string generate_pipe_name(DWORD pid);

private:
    void accept_loop();
    void handle_client(HANDLE pipe);
    void read_message(HANDLE pipe, uint8_t* buffer, DWORD size);

    std::string pipe_name_;
    HANDLE server_pipe_;
    HANDLE stop_event_;
    HANDLE accept_thread_;
    MessageHandler handler_;
    bool running_;
};

} // namespace ipc
} // namespace graft
