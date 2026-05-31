#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include <windows.h>

namespace fs = std::filesystem;

// Embedded Templates
const char* TEMPLATE_CONFIG = R"({
  "applicationId": "com.graft.sample",
  "version": "1.0.0",
  "startUrl": "http://127.0.0.1:9876/index.html",
  "window": {
    "title": "My New Graft App",
    "width": 1000,
    "height": 700,
    "resizable": true
  },
  "permissions": {
    "app": ["*"],
    "fs": ["*"],
    "os": ["*"],
    "dialog": ["*"]
  }
})";

const char* TEMPLATE_HTML = R"html(<!DOCTYPE html>
<html>
<head>
    <title>New Graft App</title>
    <style>
        body { 
            background: #0f172a; 
            color: #00ff88; 
            font-family: system-ui, sans-serif; 
            display: flex; 
            flex-direction: column; 
            align-items: center; 
            justify-content: center; 
            height: 100vh; 
            margin: 0; 
        }
        .card { 
            background: rgba(30, 41, 59, 0.7); 
            padding: 2rem; 
            border-radius: 1rem; 
            border: 1px solid rgba(0, 255, 136, 0.2); 
            text-align: center;
            box-shadow: 0 10px 25px -5px rgba(0, 0, 0, 0.3);
        }
        button {
            background: #00ff88;
            color: #0f172a;
            border: none;
            padding: 12px 24px;
            border-radius: 8px;
            font-weight: bold;
            cursor: pointer;
            margin-top: 20px;
        }
        .status { font-size: 0.8rem; color: #94a3b8; margin-top: 1rem; }
    </style>
</head>
<body>
    <div class="card">
        <h1>🌿 Graft App Alive</h1>
        <p>Your native C++ bridge is ready.</p>
        <button id="test-btn">Show Native Dialog</button>
        <div id="status" class="status">Bridge: Initializing...</div>
    </div>

    <script>
        // --- GRAFT MASTER BRIDGE ---
        const pending = new Map();
        window.__GRAFT_IPC_RESPONSE__ = (res) => {
            if (pending.has(res.id)) {
                const { resolve, reject } = pending.get(res.id);
                pending.delete(res.id);
                if (res.ok) {
                    try { resolve(JSON.parse(res.result)); } 
                    catch(e) { resolve(res.result); }
                } else {
                    reject(res.error);
                }
            }
        };

        async function callNative(method, args = {}) {
            return new Promise((resolve, reject) => {
                const id = Math.floor(Math.random() * 1000000);
                pending.set(id, { resolve, reject });
                window.chrome.webview.postMessage(JSON.stringify({
                    id, method, args: JSON.stringify(args), token: window.__GRAFT_TOKEN__
                }));
            });
        }

        async function init() {
            const status = document.getElementById('status');
            if (!window.__GRAFT_TOKEN__) {
                status.innerText = 'Bridge: Waiting for Token...';
                setTimeout(init, 500);
                return;
            }
            status.innerText = 'Bridge: Connected';
            
            document.getElementById('test-btn').onclick = async () => {
                await callNative('dialog.showMessage', { 
                    title: 'Graft Success', 
                    message: 'Native bridge is working perfectly!' 
                });
            };
        }
        init();
    </script>
</body>
</html>)html";

void print_usage() {
    std::cout << "Graft CLI v1.1.0\n\n";
    std::cout << "Usage: graft <command> [options]\n\n";
    std::cout << "Commands:\n";
    std::cout << "  create <name>   Create a new stable project\n";
    std::cout << "  doctor          Check environment health\n";
    std::cout << "  version         Show version info\n";
}

bool check_command(const std::string& cmd) {
    std::string check = cmd + " --version > nul 2>&1";
    if (cmd == "cl") check = "cl > nul 2>&1";
    return system(check.c_str()) == 0;
}

bool is_webview2_installed() {
    HKEY hKey;
    LPCWSTR subkeys[] = {
        L"SOFTWARE\\Microsoft\\EdgeUpdate\\Clients\\{F0E125D7-9591-43A3-B274-6759057947E3}",
        L"SOFTWARE\\WOW6432Node\\Microsoft\\EdgeUpdate\\Clients\\{F0E125D7-9591-43A3-B274-6759057947E3}"
    };
    for (int i = 0; i < 2; ++i) {
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, subkeys[i], 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            RegCloseKey(hKey);
            return true;
        }
    }
    return false;
}

void run_doctor() {
    std::cout << "🏥 Running Graft Doctor...\n\n";
    SetConsoleOutputCP(65001);

    bool wv2 = is_webview2_installed();
    std::cout << (wv2 ? "  ✅" : "  ❌") << " WebView2 Runtime: " << (wv2 ? "Installed" : "NOT FOUND") << "\n";

    bool cmake = check_command("cmake");
    std::cout << (cmake ? "  ✅" : "  ❌") << " CMake: " << (cmake ? "Available" : "NOT FOUND") << "\n";

    bool msvc = check_command("cl");
    std::cout << (msvc ? "  ✅" : "  ❌") << " MSVC (cl.exe): " << (msvc ? "Available" : "NOT FOUND") << "\n";

    std::cout << "\n🏁 Diagnostic complete.\n";
}

void create_project(const std::string& name) {
    std::cout << "🌿 Creating stable Graft project: " << name << "...\n";
    
    try {
        fs::path project_path = fs::current_path() / name;
        if (fs::exists(project_path)) {
            std::cerr << "Error: Directory already exists.\n";
            return;
        }

        fs::create_directories(project_path / "assets" / "app");
        
        std::ofstream config_file(project_path / "graft.config.json");
        config_file << TEMPLATE_CONFIG;
        
        std::ofstream html_file(project_path / "assets" / "app" / "index.html");
        html_file << TEMPLATE_HTML;

        std::cout << "✅ Project created successfully!\n\n";
        std::cout << "Next steps:\n";
        std::cout << "  1. Copy graft.exe and WebView2Loader.dll into the '" << name << "' folder.\n";
        std::cout << "  2. Run ./graft.exe\n";
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
    }
}

int main(int argc, char* argv[]) {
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
    } else if (cmd == "doctor") {
        run_doctor();
    } else if (cmd == "version") {
        std::cout << "Graft CLI v1.1.0 (Stable Edition)\n";
    } else {
        print_usage();
    }

    return 0;
}
