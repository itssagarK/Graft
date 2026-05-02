/**
 * Graft Pipe Server
 * 
 * Handles high-performance native communication via Win32 Named Pipes.
 * Uses async OVERLAPPED I/O for non-blocking message processing.
 * 
 * Note: postMessage is used only for the initial handshake to pass the 
 * pipe name and token to the webview. All subsequent data flows through here.
 */
#include "pipe_server.h"
#include "message.h"
#include <iostream>
#include <thread>
#include <atomic>

namespace graft {
namespace ipc {

static std::atomic<bool> g_running(false);

PipeServer::PipeServer(const std::string& pipe_name)
    : pipe_name_(pipe_name), server_pipe_(INVALID_HANDLE_VALUE),
      stop_event_(nullptr), accept_thread_(nullptr), running_(false) {
}

PipeServer::~PipeServer() {
    stop();
}

std::string PipeServer::generate_pipe_name(DWORD pid) {
    return "\\\\.\\pipe\\graft-" + std::to_string(pid);
}

void PipeServer::start() {
    if (running_) return;
    running_ = true;

    stop_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    accept_thread_ = CreateThread(nullptr, 0,
        [](LPVOID param) -> DWORD {
            static_cast<PipeServer*>(param)->accept_loop();
            return 0;
        }, this, 0, nullptr);
}

void PipeServer::stop() {
    if (!running_) return;
    running_ = false;

    if (stop_event_) {
        SetEvent(stop_event_);
    }

    if (accept_thread_) {
        WaitForSingleObject(accept_thread_, INFINITE);
        CloseHandle(accept_thread_);
        accept_thread_ = nullptr;
    }

    if (stop_event_) {
        CloseHandle(stop_event_);
        stop_event_ = nullptr;
    }

    if (server_pipe_ != INVALID_HANDLE_VALUE) {
        CloseHandle(server_pipe_);
        server_pipe_ = nullptr;
    }
}

void PipeServer::set_handler(MessageHandler handler) {
    handler_ = handler;
}

void PipeServer::accept_loop() {
    while (running_) {
        server_pipe_ = CreateNamedPipeW(
            std::wstring(pipe_name_.begin(), pipe_name_.end()).c_str(),
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            4096,
            4096,
            0,
            nullptr
        );

        if (server_pipe_ == INVALID_HANDLE_VALUE) {
            break;
        }

        BOOL connected = ConnectNamedPipe(server_pipe_, nullptr);
        if (!connected && GetLastError() != ERROR_PIPE_CONNECTED) {
            CloseHandle(server_pipe_);
            server_pipe_ = INVALID_HANDLE_VALUE;
            continue;
        }

        std::thread([this]() {
            handle_client(server_pipe_);
            server_pipe_ = INVALID_HANDLE_VALUE;
        }).detach();
    }
}

void PipeServer::handle_client(HANDLE pipe) {
    const DWORD buffer_size = 8192;
    uint8_t buffer[buffer_size];
    DWORD bytes_read = 0;

    OVERLAPPED overlap = {};
    overlap.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    if (!ReadFile(pipe, buffer, buffer_size, &bytes_read, &overlap)) {
        DWORD error = GetLastError();
        if (error == ERROR_IO_PENDING) {
            WaitForSingleObject(overlap.hEvent, INFINITE);
            GetOverlappedResult(pipe, &overlap, &bytes_read, FALSE);
        }
    }

    if (bytes_read >= 4 && handler_) {
        std::string request = unframe_message(buffer, bytes_read);
        if (!request.empty()) {
            std::string response = handler_(request);

            std::vector<uint8_t> framed = frame_message(response);
            DWORD bytes_written = 0;
            WriteFile(pipe, framed.data(), static_cast<DWORD>(framed.size()), &bytes_written, nullptr);
        }
    }

    CloseHandle(overlap.hEvent);
    CloseHandle(pipe);
}

} // namespace ipc
} // namespace graft
