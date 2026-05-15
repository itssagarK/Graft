#ifndef GRAFT_IPC_SERVER_H
#define GRAFT_IPC_SERVER_H

#include <string>
#include <functional>
#include <memory>

namespace graft {
namespace ipc {

/**
 * @brief Base interface for native IPC servers.
 * Abstraction for Windows Named Pipes and Unix Domain Sockets.
 */
class IPCServer {
public:
    using MessageHandler = std::function<std::string(const std::string&)>;

    virtual ~IPCServer() = default;

    virtual void start() = 0;
    virtual void stop() = 0;
    virtual void set_handler(MessageHandler handler) = 0;

    /**
     * @brief Factory method to create the platform-native IPC server.
     */
    static std::unique_ptr<IPCServer> create(const std::string& address);
};

} // namespace ipc
} // namespace graft

#endif
