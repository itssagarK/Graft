#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include "core/app.h"
#include "core/settings.h"

int main(int argc, char* argv[]) {
    auto& app = graft::App::instance();
    if (!app.initialize(argc, argv)) {
        return 1;
    }

    // Get config for initial window
    graft::Settings settings;
    settings.load(app.get_app_path() + "/graft.config.json");
    const auto& config = settings.get_app_config();

    // Start services
    app.start_ipc_server();
    app.start_http_server();

    // Determine startup URL (Allow CLI override for Graft Studio)
    std::string start_url = "graft://app/index.html";
    for (int i = 1; i < argc; i++) {
        if (std::string(argv[i]) == "--url" && i + 1 < argc) {
            start_url = argv[i + 1];
            break;
        }
    }

    // Create initial window (Secure protocol + Modern visuals)
    app.create_window("main", 
                      config.window.title, 
                      config.window.width, 
                      config.window.height, 
                      start_url,
                      config.window.borderless,
                      true, // Enable vibrancy by default
                      "mica");

    // Run application loop
    int result = app.run();

    // Cleanup
    app.stop_http_server();
    app.stop_ipc_server();
    app.shutdown();

    return result;
}
