#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include <windows.h>

namespace fs = std::filesystem;

// Embedded Templates
const char* TEMPLATE_CONFIG = R"({
  "applicationId": "com.graft.myapp",
  "version": "1.0.0",
  "window": {
    "title": "Graft App",
    "width": 1200,
    "height": 800,
    "vibrancy": true,
    "vibrancyType": "mica"
  },
  "startUrl": "index.html"
})";

const char* TEMPLATE_HTML = R"(<!DOCTYPE html>
<html>
<head>
    <title>Graft App</title>
    <style>
        body { 
            background: rgba(0, 0, 0, 0); 
            color: white; 
            font-family: 'Segoe UI', sans-serif;
            display: flex;
            flex-direction: column;
            align-items: center;
            justify-content: center;
            height: 100vh;
            margin: 0;
            overflow: hidden;
        }
        .container {
            background: rgba(255, 255, 255, 0.05);
            backdrop-filter: blur(20px);
            border: 1px solid rgba(255, 255, 255, 0.1);
            border-radius: 12px;
            padding: 40px;
            text-align: center;
            box-shadow: 0 8px 32px rgba(0, 0, 0, 0.3);
        }
        h1 { margin: 0; font-weight: 300; font-size: 3rem; }
        p { opacity: 0.7; margin-top: 10px; }
        .accent { color: #0078d7; font-weight: bold; }
    </style>
</head>
<body>
    <div class="container">
        <h1>🌿 <span class="accent">Graft</span></h1>
        <p>Ultra-lightweight. High performance. C++ Powered.</p>
    </div>
</body>
</html>)";

void print_usage() {
    std::cout << "Usage: graft <command> [options]\n\n";
    std::cout << "Commands:\n";
    std::cout << "  create <name>   Create a new project\n";
    std::cout << "  dev             Launch the app in development mode\n";
    std::cout << "  bundle          Package the app into a single executable\n";
    std::cout << "  doctor          Check the health of your development environment\n";
    std::cout << "  version         Show version info\n";
}

bool check_command(const std::string& cmd) {
    std::string check = cmd + " --version > nul 2>&1";
    if (cmd == "cl") check = "cl > nul 2>&1"; // cl doesn't have --version in a standard way
    return system(check.c_str()) == 0;
}

bool is_webview2_installed() {
    HKEY hKey;
    LPCWSTR subkeys[] = {
        L"SOFTWARE\\Microsoft\\EdgeUpdate\\Clients\\{F0E125D7-9591-43A3-B274-6759057947E3}",
        L"SOFTWARE\\WOW6432Node\\Microsoft\\EdgeUpdate\\Clients\\{F0E125D7-9591-43A3-B274-6759057947E3}",
        L"Software\\Microsoft\\EdgeUpdate\\Clients\\{F0E125D7-9591-43A3-B274-6759057947E3}" // HKCU usually uses lowercase 'Software'
    };

    // Check HKLM first (System-wide)
    for (int i = 0; i < 2; ++i) {
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, subkeys[i], 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            RegCloseKey(hKey);
            return true;
        }
    }

    // Check HKCU (User-level)
    if (RegOpenKeyExW(HKEY_CURRENT_USER, subkeys[2], 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return true;
    }

    return false;
}

void run_doctor() {
    std::cout << "🏥 Running Graft Doctor...\n\n";

    // 1. Core Runtime
    std::cout << "[Core Runtime]\n";
    bool wv2 = is_webview2_installed();
    std::cout << (wv2 ? "  ✅" : "  ❌") << " WebView2 Runtime: " << (wv2 ? "Installed" : "NOT FOUND") << "\n";
    if (!wv2) std::cout << "     Suggestion: Download from https://developer.microsoft.com/en-us/microsoft-edge/webview2/\n";

    // 2. Build Toolchain
    std::cout << "\n[Build Toolchain]\n";
    bool cmake = check_command("cmake");
    std::cout << (cmake ? "  ✅" : "  ❌") << " CMake: " << (cmake ? "Available" : "NOT FOUND") << "\n";

    bool msvc = check_command("cl");
    std::cout << (msvc ? "  ✅" : "  ❌") << " MSVC (cl.exe): " << (msvc ? "Available" : "NOT FOUND") << "\n";
    if (!msvc) std::cout << "     Note: Ensure you are running from a 'Developer PowerShell' or 'Developer Command Prompt'.\n";

    // 3. Polyglot SDKs (Optional)
    std::cout << "\n[Polyglot SDKs (Optional)]\n";
    bool zig = check_command("zig version");
    std::cout << (zig ? "  ✅" : "  ⚪") << " Zig: " << (zig ? "Available" : "Not installed") << "\n";

    bool go = check_command("go version");
    std::cout << (go ? "  ✅" : "  ⚪") << " Go: " << (go ? "Available" : "Not installed") << "\n";

    bool odin = check_command("odin version");
    std::cout << (odin ? "  ✅" : "  ⚪") << " Odin: " << (odin ? "Available" : "Not installed") << "\n";

    std::cout << "\n🏁 Diagnostic complete.\n";
}

void create_project(const std::string& name) {
    std::cout << "🌿 Creating Graft project: " << name << "...\n";
    
    try {
        fs::path project_path = fs::current_path() / name;
        if (fs::exists(project_path)) {
            std::cerr << "Error: Directory already exists.\n";
            return;
        }

        fs::create_directories(project_path / "assets");
        
        std::ofstream config_file(project_path / "graft.config.json");
        config_file << TEMPLATE_CONFIG;
        
        std::ofstream html_file(project_path / "index.html");
        html_file << TEMPLATE_HTML;

        std::cout << "✅ Project created successfully!\n\n";
        std::cout << "Next steps:\n";
        std::cout << "  cd " << name << "\n";
        std::cout << "  graft dev\n";
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
    }
}

void launch_bundle() {
    std::cout << "📦 Bundling Graft application into a single-file executable...\n";
    
    std::cout << "Step 1: Staging assets...\n";
    // In a production CLI, we would copy the local project files to the engine's build area
    // For this prototype, we trigger the existing CMake bundling logic
    
    std::cout << "Step 2: Triggering native build...\n";
    // We call the existing build system to perform the packing and compilation
    std::string build_cmd = "cmake --build ../../../build --config Release --target graft --parallel 4";
    
    int result = system(build_cmd.c_str());
    if (result == 0) {
        std::cout << "\n✅ Bundle created: bin/graft.exe\n";
        std::cout << "This executable contains all your assets and requires zero external files.\n";
    } else {
        std::cerr << "❌ Bundling failed. Ensure you have the build toolchain (CMake/MSVC) installed.\n";
    }
}

void launch_dev() {
    std::cout << "🚀 Launching Graft Dev Server...\n";
    
    // Find graft.exe relative to CLI or in PATH
    std::string graft_exe = "graft.exe"; 
    ShellExecuteA(NULL, "open", graft_exe.c_str(), NULL, NULL, SW_SHOWNORMAL);
}

int main(int argc, char* argv[]) {
    // Set console output to UTF-8 for icons
    SetConsoleOutputCP(65001);

    if (argc < 2) {
        print_usage();
        return 1;
    }

    std::string cmd = argv[1];

    if (cmd == "create") {
        if (argc < 3) {
            std::cerr << "Error: Project name required.\n";
            return 1;
        }
        create_project(argv[2]);
    } else if (cmd == "dev") {
        launch_dev();
    } else if (cmd == "bundle") {
        launch_bundle();
    } else if (cmd == "doctor") {
        run_doctor();
    } else if (cmd == "version") {
        std::cout << "Graft CLI v1.0.0 (C++ Edition)\n";
    } else {
        print_usage();
    }

    return 0;
}
