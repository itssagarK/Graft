/**
 * Graft Named Pipe Server
 * 
 * Handles high-performance native communication via Win32 Named Pipes.
 * Uses async OVERLAPPED I/O for non-blocking message processing.
 * Supports persistent connections with multiple messages per client.
 * Specialized for Windows.
 */

#include "pipe_server.h"
#include "message.h"
#include "../core/logger.h"
#include <thread>
#include <vector>

namespace graft {
namespace ipc {

NamedPipeServer::NamedPipeServer(const std::string& pipe_name)
    : pipe_name_(pipe_name),
      stop_event_(nullptr), accept_thread_(nullptr), running_(false) {
}

NamedPipeServer::~NamedPipeServer() {
    stop();
}

std::string NamedPipeServer::generate_pipe_name(DWORD pid) {
    return "\\\\.\\pipe\\graft-" + std::to_string(pid);
}

void NamedPipeServer::start() {
    if (running_) return;
    running_ = true;

    stop_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    accept_thread_ = CreateThread(nullptr, 0,
        [](LPVOID param) -> DWORD {
            static_cast<NamedPipeServer*>(param)->accept_loop();
            return 0;
        }, this, 0, nullptr);
}

void NamedPipeServer::stop() {
    if (!running_) return;
    running_ = false;

    if (stop_event_) {
        SetEvent(stop_event_);
    }

    if (accept_thread_) {
        WaitForSingleObject(accept_thread_, 5000);
        CloseHandle(accept_thread_);
        accept_thread_ = nullptr;
    }

    if (stop_event_) {
        CloseHandle(stop_event_);
        stop_event_ = nullptr;
    }
}

void NamedPipeServer::set_handler(MessageHandler handler) {
    handler_ = handler;
}

void NamedPipeServer::accept_loop() {
    while (running_) {
        // Create a NEW pipe instance for each client
        HANDLE pipe = CreateNamedPipeA(
            pipe_name_.c_str(),
            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            65536,
            65536,
            0,
            nullptr
        );

        if (pipe == INVALID_HANDLE_VALUE) {
            GLOG_ERROR("Failed to create pipe: " + std::to_string(GetLastError()));
            break;
        }

        OVERLAPPED connect_overlap = {};
        connect_overlap.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);

        BOOL connected = ConnectNamedPipe(pipe, &connect_overlap);
        DWORD connect_error = GetLastError();

        if (!connected) {
            if (connect_error == ERROR_IO_PENDING) {
                HANDLE events[2] = { stop_event_, connect_overlap.hEvent };
                DWORD wait = WaitForMultipleObjects(2, events, FALSE, INFINITE);
                CloseHandle(connect_overlap.hEvent);
                if (wait == WAIT_OBJECT_0) {
                    CancelIo(pipe);
                    CloseHandle(pipe);
                    break;
                }
            } else if (connect_error != ERROR_PIPE_CONNECTED) {
                CloseHandle(connect_overlap.hEvent);
                CloseHandle(pipe);
                continue;
            } else {
                CloseHandle(connect_overlap.hEvent);
            }
        } else {
            CloseHandle(connect_overlap.hEvent);
        }

        std::thread([this, pipe]() {
            handle_client(pipe);
        }).detach();
    }
}

void NamedPipeServer::handle_client(HANDLE pipe) {
    while (running_) {
        std::vector<uint8_t> full_message;
        std::vector<uint8_t> buffer(65536);
        DWORD bytes_read = 0;
        
        OVERLAPPED overlap = {};
        overlap.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);

        bool client_active = true;
        do {
            BOOL success = ReadFile(pipe, buffer.data(), static_cast<DWORD>(buffer.size()), &bytes_read, &overlap);
            DWORD last_error = GetLastError();

            if (!success && last_error == ERROR_IO_PENDING) {
                WaitForSingleObject(overlap.hEvent, INFINITE);
                success = GetOverlappedResult(pipe, &overlap, &bytes_read, FALSE);
                last_error = GetLastError();
            }

            if (success || last_error == ERROR_MORE_DATA) {
                if (bytes_read > 0) {
                    full_message.insert(full_message.end(), buffer.begin(), buffer.begin() + bytes_read);
                }
            }

            if (success) break; 
            
            if (last_error == ERROR_MORE_DATA) {
                ResetEvent(overlap.hEvent);
                continue;
            }

            client_active = false;
            break;
        } while (true);

        CloseHandle(overlap.hEvent);
        if (!client_active) break;

        if (!full_message.empty() && handler_) {
            std::string request = unframe_message(full_message.data(), full_message.size());
            if (!request.empty()) {
                std::string response = handler_(request);
                std::vector<uint8_t> framed = frame_message(response);
                DWORD written = 0;
                WriteFile(pipe, framed.data(), static_cast<DWORD>(framed.size()), &written, nullptr);
                FlushFileBuffers(pipe);
            }
        }
    }

    DisconnectNamedPipe(pipe);
    CloseHandle(pipe);
}

} // namespace ipc
} // namespace graft
