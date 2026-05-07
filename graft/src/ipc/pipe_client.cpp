#include "ipc/pipe_client.h"
#include "core/logger.h"
#include "core/helpers.h"

namespace graft {
namespace ipc {

PipeClient::PipeClient(const std::string& pipe_name) : pipe_name_(pipe_name) {}

PipeClient::~PipeClient() {
    close();
}

bool PipeClient::connect(int timeout_ms) {
    std::wstring wpipe_name = helpers::utf8_to_wide(pipe_name_);
    
    while (true) {
        pipe_handle_ = CreateFileW(
            wpipe_name.c_str(),
            GENERIC_READ | GENERIC_WRITE,
            0,
            nullptr,
            OPEN_EXISTING,
            0,
            nullptr
        );

        if (pipe_handle_ != INVALID_HANDLE_VALUE) break;

        if (GetLastError() != ERROR_PIPE_BUSY) {
            GLOG_ERROR("Could not open pipe: " + std::to_string(GetLastError()));
            return false;
        }

        if (!WaitNamedPipeW(wpipe_name.c_str(), timeout_ms)) {
            GLOG_ERROR("Could not wait for pipe: " + std::to_string(GetLastError()));
            return false;
        }
    }

    DWORD mode = PIPE_READMODE_MESSAGE;
    if (!SetNamedPipeHandleState(pipe_handle_, &mode, nullptr, nullptr)) {
        GLOG_ERROR("SetNamedPipeHandleState failed: " + std::to_string(GetLastError()));
        return false;
    }

    return true;
}

bool PipeClient::send_message(const std::string& msg) {
    if (pipe_handle_ == INVALID_HANDLE_VALUE) return false;

    DWORD written;
    BOOL success = WriteFile(
        pipe_handle_,
        msg.c_str(),
        static_cast<DWORD>(msg.size()),
        &written,
        nullptr
    );

    return success && written == msg.size();
}

std::string PipeClient::receive_message() {
    if (pipe_handle_ == INVALID_HANDLE_VALUE) return "";

    char buffer[65536];
    DWORD read;
    BOOL success = ReadFile(
        pipe_handle_,
        buffer,
        sizeof(buffer) - 1,
        &read,
        nullptr
    );

    if (success && read > 0) {
        buffer[read] = '\0';
        return std::string(buffer, read);
    }

    return "";
}

void PipeClient::close() {
    if (pipe_handle_ != INVALID_HANDLE_VALUE) {
        CloseHandle(pipe_handle_);
        pipe_handle_ = INVALID_HANDLE_VALUE;
    }
}

} // namespace ipc
} // namespace graft
