#include <iostream>
#include <string>
#include <windows.h>
#include <thread>
#include <chrono>

int main(int argc, char* argv[]) {
    if (argc < 4) {
        std::cerr << "Usage: graft-updater.exe [PID] [Source_Temp] [Target_Dest]" << std::endl;
        return 1;
    }

    DWORD pid = std::stoul(argv[1]);
    std::string source = argv[2];
    std::string target = argv[3];

    // 1. Wait for the main process to exit
    HANDLE hProcess = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (hProcess) {
        WaitForSingleObject(hProcess, INFINITE);
        CloseHandle(hProcess);
    }

    // Give some time for OS to release all file locks
    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    // 2. Perform replacement
    // Note: We use CopyFile or MoveFileEx. CopyFile is safer if target is on same volume.
    if (!CopyFileA(source.c_str(), target.c_str(), FALSE)) {
        DWORD err = GetLastError();
        std::cerr << "Failed to replace executable: " << err << std::endl;
        
        // Even if replacement fails, try to restart the original app so user isn't stuck
    } else {
        // Cleanup temp file
        DeleteFileA(source.c_str());
    }

    // 3. Restart the main application
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi = {};
    if (CreateProcessA(nullptr, const_cast<char*>(target.c_str()), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    } else {
        std::cerr << "Failed to restart application: " << GetLastError() << std::endl;
        return 2;
    }

    return 0;
}
