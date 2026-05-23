#include <graft/graft_plugin_cpp.h>
#include "../../src/core/helpers.h"
#include <fstream>
#include <mutex>

using json = nlohmann::json;

class StorePlugin : public graft::Plugin {
public:
    void on_init(graft::PluginContext& ctx) override {
        ctx_ = &ctx;
        app_secret_ = ctx.get_config("appSecret");
        if (app_secret_.empty()) app_secret_ = "graft-default-secret";
        
        std::string app_path = ctx.get_app_path();
        if (app_path.empty()) app_path = ".";
        
        store_path_ = graft::helpers::join_path(app_path, "store.json");
        load_store();
        ctx.log_info("graft-store plugin initialized. Path: " + store_path_);
    }

    ::GraftValue on_call(const std::string& method, const json& args) override {
        std::lock_guard<std::mutex> lock(mutex_);
        
        if (method == "storage.set" || method == "set") {
            std::string key = args.value("key", "");
            if (key.empty()) return graft::PluginResult::error("Key is required");
            
            json val = args["value"];
            bool encrypt = args.value("encrypt", false);
            
            if (encrypt) {
                std::string s_val = val.dump();
                std::string encrypted = graft::helpers::encrypt_aes256(s_val, app_secret_);
                if (encrypted.empty()) return graft::PluginResult::error("Encryption failed");
                store_data_[key] = "ENC:" + encrypted;
            } else {
                store_data_[key] = val;
            }
            
            save_store();
            return graft::PluginResult::ok();
        }
        else if (method == "storage.get" || method == "get") {
            std::string key = args.value("key", "");
            if (key.empty()) return graft::PluginResult::error("Key is required");
            
            if (!store_data_.contains(key)) return graft::PluginResult::from_value(nullptr);
            
            json val = store_data_[key];
            if (val.is_string()) {
                std::string s_val = val.get<std::string>();
                if (graft::helpers::starts_with(s_val, "ENC:")) {
                    std::string encrypted = s_val.substr(4);
                    std::string decrypted = graft::helpers::decrypt_aes256(encrypted, app_secret_);
                    if (decrypted.empty()) return graft::PluginResult::error("Decryption failed");
                    try {
                        return graft::PluginResult::from_value(json::parse(decrypted));
                    } catch (...) {
                        return graft::PluginResult::error("Failed to parse decrypted data");
                    }
                }
            }
            
            return graft::PluginResult::from_value(val);
        }
        else if (method == "storage.delete" || method == "delete") {
            std::string key = args.value("key", "");
            if (store_data_.contains(key)) {
                store_data_.erase(key);
                save_store();
            }
            return graft::PluginResult::ok();
        }
        else if (method == "storage.clear" || method == "clear") {
            store_data_ = json::object();
            save_store();
            return graft::PluginResult::ok();
        }

        return graft::PluginResult::error("Unknown method: " + method);
    }

private:
    graft::PluginContext* ctx_ = nullptr;
    std::string store_path_;
    std::string app_secret_;
    json store_data_ = json::object();
    std::mutex mutex_;

    void load_store() {
        std::ifstream file(store_path_);
        if (file.is_open()) {
            try {
                file >> store_data_;
            } catch (...) {
                store_data_ = json::object();
            }
        }
    }

    void save_store() {
        std::ofstream file(store_path_);
        if (file.is_open()) {
            file << store_data_.dump(4);
        }
    }
};

GRAFT_PLUGIN(StorePlugin)
