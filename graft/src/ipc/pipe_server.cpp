/**
 * Graft Pipe Server
 * 
 * Handles high-performance native communication via Win32 Named Pipes.
 * Uses async OVERLAPPED I/O for non-blocking message processing.
 * Supports persistent connections with multiple messages per connection.
 */
#include "pipe_server.h"
#include "message.h"
#include "../core/logger.h"
#include <iostream>
#include <thread>
#include <atomic>
#include <mutex>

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
        // Create a NEW pipe instance for each client (no shared member variable!)
        HANDLE pipe = CreateNamedPipeA(
            pipe_name_.c_str(),
            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            8192,
            8192,
            0,
            nullptr
        );

        if (pipe == INVALID_HANDLE_VALUE) {
            GLOG_ERROR("Failed to create pipe: " + std::to_string(GetLastError()));
            break;
        }

        // Use OVERLAPPED for ConnectNamedPipe so we can cancel on shutdown
        OVERLAPPED connect_overlap = {};
        connect_overlap.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);

        BOOL connected = ConnectNamedPipe(pipe, &connect_overlap);
        DWORD connect_error = GetLastError();

        if (!connected) {
            if (connect_error == ERROR_IO_PENDING) {
                // Wait for either a client connection or the stop event
                HANDLE events[2] = { stop_event_, connect_overlap.hEvent };
                DWORD wait = WaitForMultipleObjects(2, events, FALSE, INFINITE);

                CloseHandle(connect_overlap.hEvent);

                if (wait == WAIT_OBJECT_0) {
                    // Stop requested
                    CancelIo(pipe);
                    CloseHandle(pipe);
                    break;
                }
                // Client connected (WAIT_OBJECT_0 + 1)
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

        // Handle client in a new thread — pipe is a local variable, not a member
        std::thread([this, pipe]() {
            handle_client(pipe);
        }).detach();
    }
}

void NamedPipeServer::handle_client(HANDLE pipe) {
    const DWORD buffer_size = 65536;
    std::vector<uint8_t> buffer(buffer_size);

    // Persistent connection: read multiple messages until client disconnects
    while (running_) {
        DWORD bytes_read = 0;
        OVERLAPPED overlap = {};
        overlap.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);

        if (!ReadFile(pipe, buffer.data(), buffer_size, &bytes_read, &overlap)) {
            DWORD error = GetLastError();
            if (error == ERROR_IO_PENDING) {
                // Wait with timeout so we can check running_ periodically
                DWORD wait = WaitForSingleObject(overlap.hEvent, 5000);
                if (wait == WAIT_TIMEOUT) {
                    CloseHandle(overlap.hEvent);
                    continue;
                }
                if (wait != WAIT_OBJECT_0) {
                    CloseHandle(overlap.hEvent);
                    break;
                }
                GetOverlappedResult(pipe, &overlap, &bytes_read, FALSE);
            } else if (error == ERROR_BROKEN_PIPE || error == ERROR_NO_DATA) {
                CloseHandle(overlap.hEvent);
                break; // Client disconnected
            } else {
                CloseHandle(overlap.hEvent);
                break;
            }
        }

        CloseHandle(overlap.hEvent);

        if (bytes_read >= 4 && handler_) {
            std::string request = unframe_message(buffer.data(), bytes_read);
            if (!request.empty()) {
                std::string response = handler_(request);

                std::vector<uint8_t> framed = frame_message(response);
                DWORD bytes_written = 0;
                WriteFile(pipe, framed.data(), static_cast<DWORD>(framed.size()),
                    &bytes_written, nullptr);
                FlushFileBuffers(pipe);
            }
        } else if (bytes_read == 0) {
            break; // Client disconnected
        }
    }

    DisconnectNamedPipe(pipe);
    CloseHandle(pipe);
}

} // namespace ipc
} // namespace graft
