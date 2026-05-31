#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include "core/app.h"
#include "core/settings.h"

int main(int argc, char* argv[]) {
    auto& app = graft::App::instance();
    
    // 1. Parse --config argument
    std::string config_name = "graft.config.json";
    for (int i = 1; i < argc - 1; ++i) {
        if (std::string(argv[i]) == "--config") {
            config_name = argv[i+1];
        }
    }

    // 2. Initialize App with specific config
    if (!app.initialize(argc, argv)) {
        return 1;
    }

    // 3. Load Config for Window Settings
    graft::Settings settings;
    settings.load(app.get_app_path() + "/" + config_name);
    const auto& config = settings.get_app_config();

    // 4. Start Services
    app.start_ipc_server();
    app.start_http_server();

    // 5. Determine URL (Config default or CLI override)
    std::string start_url = config.startUrl;
    for (int i = 1; i < argc; i++) {
        if (std::string(argv[i]) == "--url" && i + 1 < argc) {
            start_url = argv[i + 1];
            break;
        }
    }

    // 6. Create Main Window
    app.create_window("main", 
                      config.window.title, 
                      config.window.width, 
                      config.window.height, 
                      start_url,
                      config.window.borderless,
                      true, // Enable vibrancy
                      "mica");

    // 7. Run Loop
    int result = app.run();

    // 8. Cleanup
    app.stop_http_server();
    app.stop_ipc_server();
    app.shutdown();

    return result;
}
