#include "message.h"
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace graft {
namespace ipc {

std::string Message::to_json() const {
    json j = {
        {"id", id},
        {"token", token},
        {"method", method},
        {"args", args.empty() ? nullptr : json::parse(args)}
    };
    if (!window_id.empty()) {
        j["windowId"] = window_id;
    }
    if (!buffers.empty()) {
        json b_array = json::array();
        for (const auto& b : buffers) {
            b_array.push_back({{"name", b.name}, {"size", b.size}});
        }
        j["buffers"] = b_array;
    }
    return j.dump();
}

Message Message::parse(const std::string& json_str) {
    json j = json::parse(json_str);
    Message msg;
    msg.id = j.value("id", 0);
    msg.token = j.value("token", "");
    msg.method = j.value("method", "");
    msg.window_id = j.value("windowId", "");
    if (j.contains("args") && !j["args"].is_null()) {
        msg.args = j["args"].dump();
    }
    if (j.contains("buffers") && j["buffers"].is_array()) {
        for (const auto& b : j["buffers"]) {
            msg.buffers.push_back({b.value("name", ""), b.value("size", 0u)});
        }
    }
    return msg;
}

std::string Response::to_json() const {
    json j = {
        {"id", id},
        {"ok", ok}
    };
    if (ok) {
        if (!data.empty()) {
            j["data"] = json::parse(data);
        } else {
            j["data"] = nullptr;
        }

        if (!buffers.empty()) {
            json b_array = json::array();
            for (const auto& b : buffers) {
                b_array.push_back({{"name", b.name}, {"size", b.size}});
            }
            j["buffers"] = b_array;
        }
    } else {
        j["error"] = error;
    }
    return j.dump();
}

std::vector<uint8_t> frame_message(const std::string& json) {
    uint32_t len = static_cast<uint32_t>(json.size());
    std::vector<uint8_t> frame;
    frame.reserve(4 + len);
    // Length prefix (little-endian)
    frame.push_back(static_cast<uint8_t>(len));
    frame.push_back(static_cast<uint8_t>(len >> 8));
    frame.push_back(static_cast<uint8_t>(len >> 16));
    frame.push_back(static_cast<uint8_t>(len >> 24));
    // JSON body
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(json.c_str());
    frame.insert(frame.end(), bytes, bytes + len);
    return frame;
}

std::string unframe_message(const std::uint8_t* data, std::size_t size) {
    if (size < 4) return "";
    uint32_t len = data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24);
    if (size < 4 + len) return "";
    return std::string(reinterpret_cast<const char*>(data + 4), len);
}

} // namespace ipc
} // namespace graft
