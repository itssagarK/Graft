#include "ipc_server.h"
#ifdef _WIN32
#include "pipe_server.h"
#else
#include "unix_socket_server.h"
#endif

namespace graft {
namespace ipc {

std::unique_ptr<IPCServer> IPCServer::create(const std::string& address) {
#ifdef _WIN32
    return std::make_unique<NamedPipeServer>(address);
#else
    return std::make_unique<UnixDomainSocketServer>(address);
#endif
}

} // namespace ipc
} // namespace graft
