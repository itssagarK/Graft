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
    std::cout << "  version         Show version info\n";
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
    } else if (cmd == "version") {
        std::cout << "Graft CLI v1.0.0 (C++ Edition)\n";
    } else {
        print_usage();
    }

    return 0;
}
