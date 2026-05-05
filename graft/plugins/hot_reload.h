#ifndef GRAFT_PLUGIN_HOT_RELOAD_H
#define GRAFT_PLUGIN_HOT_RELOAD_H

#include <string>
#include <functional>
#include <memory>

namespace graft {
namespace plugins {

class HotReload {
public:
    using ChangeCallback = std::function<void(const std::string& plugin_name, const std::string& change_type)>;

    HotReload();
    ~HotReload();

    void start_watching(const std::string& plugin_dir);
    void stop_watching();

    void set_callback(ChangeCallback cb);

    static HotReload& instance();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace plugins
} // namespace graft

#endif // GRAFT_PLUGIN_HOT_RELOAD_H
