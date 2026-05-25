#include <iostream>
#include <thread>
#include <chrono>
#include <filesystem>
#include "core/app.h"
#include "core/settings.h"
#include "plugins_system/loader.h"

namespace fs = std::filesystem;

int main(int argc, char* argv[]) {
    auto& app = graft::App::instance();
    
    // Custom init to force test settings
    if (!app.initialize(argc, argv)) {
        std::cerr << "App failed to initialize" << std::endl;
        return 1;
    }

    std::string test_dir = app.get_app_path() + "/tests/integration";
    
    // Manually load the test plugin
#ifdef _WIN32
    std::string plugin_ext = ".dll";
#elif defined(__APPLE__)
    std::string plugin_ext = ".dylib";
#else
    std::string plugin_ext = ".so";
#endif

    std::string plugin_path = app.get_app_path() + "/plugins/integration_test_plugin" + plugin_ext;
    graft::plugins::PluginLoader::instance().load_plugin("test_plugin", plugin_path);

    // Start services
    app.start_ipc_server();
    app.start_http_server();

    // Create test runner window
    app.create_window("main", 
                      "Graft Integration Test", 
                      800, 600, 
                      "graft://app/tests/integration/index.html");

    // Integration tests usually run headlessly or with a timeout in CI
    // For this implementation, we run the app and allow the user to see the result
    int result = app.run();

    app.stop_http_server();
    app.stop_ipc_server();
    app.shutdown();

    return result;
}
