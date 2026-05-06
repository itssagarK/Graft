#ifndef GRAFT_HELPERS_H
#define GRAFT_HELPERS_H

#include <string>
#include <vector>
#include <algorithm>

namespace graft {
namespace helpers {

// String utilities
std::vector<std::string> split(const std::string& str, char delimiter);
std::string trim(const std::string& str);
std::string to_lower(const std::string& str);
bool starts_with(const std::string& str, const std::string& prefix);
bool ends_with(const std::string& str, const std::string& suffix);

// URL utilities
std::string url_decode(const std::string& encoded);
std::string url_encode(const std::string& decoded);

// Path utilities
std::string normalize_path(const std::string& path);
std::string join_path(const std::string& base, const std::string& relative);
std::string get_extension(const std::string& path);
std::string get_filename(const std::string& path);
std::string get_directory(const std::string& path);
bool is_path_within(const std::string& child, const std::string& parent);

// Wide string conversion (proper Unicode)
std::wstring utf8_to_wide(const std::string& utf8);
std::string wide_to_utf8(const std::wstring& wide);

// Content type detection
std::string get_content_type(const std::string& extension);

// JSON string escaping
std::string json_escape(const std::string& str);

} // namespace helpers
} // namespace graft

#endif
