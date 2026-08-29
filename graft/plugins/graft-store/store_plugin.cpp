#include <graft/graft_plugin_cpp.h>
#include "../../src/core/helpers.h"
#include <fstream>
#include <mutex>

using json = nlohmann::json;

#ifdef _WIN32
#include <windows.h>
#include <wincrypt.h>
#pragma comment(lib, "crypt32.lib")

static std::string encrypt_dpapi(const std::string& plain_text) {
    DATA_BLOB in_blob;
    in_blob.pbData = (BYTE*)plain_text.data();
    in_blob.cbData = (DWORD)plain_text.size();

    DATA_BLOB out_blob;
    if (CryptProtectData(&in_blob, L"Graft Secure Storage", nullptr, nullptr, nullptr, 0, &out_blob)) {
        std::vector<unsigned char> data(out_blob.pbData, out_blob.pbData + out_blob.cbData);
        LocalFree(out_blob.pbData);
        return graft::helpers::base64_encode(data);
    }
    return "";
}

static std::string decrypt_dpapi(const std::string& base64_cipher) {
    auto data = graft::helpers::base64_decode(base64_cipher);
    if (data.empty()) return "";

    DATA_BLOB in_blob;
    in_blob.pbData = data.data();
    in_blob.cbData = (DWORD)data.size();

    DATA_BLOB out_blob;
    if (CryptUnprotectData(&in_blob, nullptr, nullptr, nullptr, nullptr, 0, &out_blob)) {
        std::string plain(reinterpret_cast<char*>(out_blob.pbData), out_blob.cbData);
        LocalFree(out_blob.pbData);
        return plain;
    }
    return "";
}
#endif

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
        
        if (method == "storage.set" || method == "set" || method == "storage.secureSet" || method == "secureSet") {
            std::string key = args.value("key", "");
            if (key.empty()) return graft::PluginResult::error("Key is required");
            
            json val = args["value"];
            bool encrypt = args.value("encrypt", false);
            bool secure = (method == "storage.secureSet" || method == "secureSet") || args.value("secure", false);
            
            if (secure) {
#ifdef _WIN32
                std::string s_val = val.dump();
                std::string encrypted = encrypt_dpapi(s_val);
                if (encrypted.empty()) return graft::PluginResult::error("DPAPI secure encryption failed");
                store_data_[key] = "DPAPI:" + encrypted;
#else
                return graft::PluginResult::error("Hardware secure storage is only supported on Windows");
#endif
            } else if (encrypt) {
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
        else if (method == "storage.get" || method == "get" || method == "storage.secureGet" || method == "secureGet") {
            std::string key = args.value("key", "");
            if (key.empty()) return graft::PluginResult::error("Key is required");
            
            if (!store_data_.contains(key)) return graft::PluginResult::from_value(nullptr);
            
            json val = store_data_[key];
            if (val.is_string()) {
                std::string s_val = val.get<std::string>();
                if (graft::helpers::starts_with(s_val, "DPAPI:")) {
#ifdef _WIN32
                    std::string encrypted = s_val.substr(6);
                    std::string decrypted = decrypt_dpapi(encrypted);
                    if (decrypted.empty()) return graft::PluginResult::error("DPAPI decryption failed");
                    try {
                        return graft::PluginResult::from_value(json::parse(decrypted));
                    } catch (...) {
                        return graft::PluginResult::error("Failed to parse decrypted data");
                    }
#else
                    return graft::PluginResult::error("DPAPI decryption not supported on this platform");
#endif
                } else if (graft::helpers::starts_with(s_val, "ENC:")) {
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
