#include "diff_engine.h"

#include <algorithm>
#include <sstream>

namespace graft {
namespace vcs {

namespace {

constexpr size_t kBinaryProbeBytes = 8192;
constexpr size_t kMaxLcsCells      = 4'000'000;

enum class OpKind { Equal, Delete, Insert };

struct EditOp {
    OpKind kind;
    size_t old_line; // 0-based
    size_t new_line; // 0-based
    std::string text;
};

std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    if (text.empty()) return lines;
    size_t start = 0;
    while (start < text.size()) {
        size_t nl = text.find('\n', start);
        if (nl == std::string::npos) {
            lines.push_back(text.substr(start));
            break;
        }
        size_t len = nl - start;
        if (len > 0 && text[start + len - 1] == '\r') --len;
        lines.push_back(text.substr(start, len));
        start = nl + 1;
    }
    return lines;
}

std::vector<EditOp> compute_ops(const std::vector<std::string>& a,
                                const std::vector<std::string>& b) {
    const size_t n = a.size();
    const size_t m = b.size();

    // Trim common prefix and suffix first for speed on large edits.
    size_t prefix = 0;
    while (prefix < n && prefix < m && a[prefix] == b[prefix]) {
        ++prefix;
    }
    size_t suffix = 0;
    while (suffix < (n - prefix) && suffix < (m - prefix) &&
           a[n - 1 - suffix] == b[m - 1 - suffix]) {
        ++suffix;
    }

    std::vector<EditOp> ops;
    ops.reserve(n + m);

    for (size_t i = 0; i < prefix; ++i) {
        ops.push_back({OpKind::Equal, i, i, a[i]});
    }

    const size_t mid_n = n - prefix - suffix;
    const size_t mid_m = m - prefix - suffix;

    if (mid_n > 0 && mid_m > 0 && mid_n * mid_m <= kMaxLcsCells) {
        const size_t cols = mid_m + 1;
        std::vector<uint32_t> dp((mid_n + 1) * cols, 0);
        for (size_t i = mid_n; i-- > 0;) {
            for (size_t j = mid_m; j-- > 0;) {
                if (a[prefix + i] == b[prefix + j]) {
                    dp[i * cols + j] = dp[(i + 1) * cols + (j + 1)] + 1;
                } else {
                    dp[i * cols + j] = (std::max)(dp[(i + 1) * cols + j], dp[i * cols + (j + 1)]);
                }
            }
        }

        size_t i = 0;
        size_t j = 0;
        while (i < mid_n && j < mid_m) {
            if (a[prefix + i] == b[prefix + j]) {
                ops.push_back({OpKind::Equal, prefix + i, prefix + j, a[prefix + i]});
                ++i;
                ++j;
            } else if (dp[(i + 1) * cols + j] >= dp[i * cols + (j + 1)]) {
                ops.push_back({OpKind::Delete, prefix + i, prefix + j, a[prefix + i]});
                ++i;
            } else {
                ops.push_back({OpKind::Insert, prefix + i, prefix + j, b[prefix + j]});
                ++j;
            }
        }
        while (i < mid_n) {
            ops.push_back({OpKind::Delete, prefix + i, prefix + mid_m, a[prefix + i]});
            ++i;
        }
        while (j < mid_m) {
            ops.push_back({OpKind::Insert, prefix + mid_n, prefix + j, b[prefix + j]});
            ++j;
        }
    } else {
        // Linear-time fallback for very large files (keeps multi-MB diffs instant).
        for (size_t i = 0; i < mid_n; ++i) {
            ops.push_back({OpKind::Delete, prefix + i, prefix, a[prefix + i]});
        }
        for (size_t j = 0; j < mid_m; ++j) {
            ops.push_back({OpKind::Insert, prefix + mid_n, prefix + j, b[prefix + j]});
        }
    }

    for (size_t k = 0; k < suffix; ++k) {
        size_t ai = n - suffix + k;
        size_t bi = m - suffix + k;
        ops.push_back({OpKind::Equal, ai, bi, a[ai]});
    }

    return ops;
}

} // namespace

bool DiffEngine::is_binary(const std::vector<uint8_t>& bytes) {
    const size_t limit = (std::min)(bytes.size(), kBinaryProbeBytes);
    for (size_t i = 0; i < limit; ++i) {
        if (bytes[i] == 0) return true;
    }
    return false;
}

DiffResult DiffEngine::unified_diff(const std::string& path,
                                    const std::string& old_text,
                                    const std::string& new_text,
                                    int context_lines) {
    DiffResult res;
    if (old_text == new_text) return res;
    if (context_lines < 0) context_lines = 0;

    const auto a = split_lines(old_text);
    const auto b = split_lines(new_text);
    const auto ops = compute_ops(a, b);

    // Collect indices of changed ops.
    std::vector<size_t> changed;
    for (size_t i = 0; i < ops.size(); ++i) {
        if (ops[i].kind != OpKind::Equal) {
            changed.push_back(i);
            if (ops[i].kind == OpKind::Insert) ++res.additions;
            else ++res.deletions;
        }
    }
    if (changed.empty()) return res;

    res.files_changed = 1;
    std::ostringstream oss;
    oss << "--- a/" << path << "\n";
    oss << "+++ b/" << path << "\n";

    const size_t ctx = static_cast<size_t>(context_lines);
    size_t idx = 0;
    while (idx < changed.size()) {
        size_t start = changed[idx] > ctx ? changed[idx] - ctx : 0;
        size_t end = (std::min)(ops.size(), changed[idx] + ctx + 1);
        ++idx;

        while (idx < changed.size()) {
            size_t next_start = changed[idx] > ctx ? changed[idx] - ctx : 0;
            if (next_start <= end) {
                end = (std::min)(ops.size(), changed[idx] + ctx + 1);
                ++idx;
            } else {
                break;
            }
        }

        size_t old_count = 0;
        size_t new_count = 0;
        size_t old_start = ops[start].old_line + 1;
        size_t new_start = ops[start].new_line + 1;
        for (size_t k = start; k < end; ++k) {
            if (ops[k].kind == OpKind::Equal) { ++old_count; ++new_count; }
            else if (ops[k].kind == OpKind::Delete) { ++old_count; }
            else { ++new_count; }
        }
        if (old_count == 0) old_start = ops[start].old_line;
        if (new_count == 0) new_start = ops[start].new_line;

        oss << "@@ -" << old_start << "," << old_count
            << " +" << new_start << "," << new_count << " @@\n";
        ++res.hunks;

        for (size_t k = start; k < end; ++k) {
            if (ops[k].kind == OpKind::Equal) oss << ' ' << ops[k].text << '\n';
            else if (ops[k].kind == OpKind::Delete) oss << '-' << ops[k].text << '\n';
            else oss << '+' << ops[k].text << '\n';
        }
    }

    res.unified = oss.str();
    return res;
}

DiffResult DiffEngine::diff_bytes(const std::string& path,
                                  const std::vector<uint8_t>& old_bytes,
                                  const std::vector<uint8_t>& new_bytes,
                                  int context_lines) {
    DiffResult res;
    if (old_bytes == new_bytes) return res;

    if (is_binary(old_bytes) || is_binary(new_bytes)) {
        res.files_changed = 1;
        res.hunks = 1;
        res.unified = "--- a/" + path + "\n+++ b/" + path +
                      "\nBinary files a/" + path + " and b/" + path + " differ\n";
        return res;
    }

    std::string old_str(reinterpret_cast<const char*>(old_bytes.data()), old_bytes.size());
    std::string new_str(reinterpret_cast<const char*>(new_bytes.data()), new_bytes.size());
    return unified_diff(path, old_str, new_str, context_lines);
}

} // namespace vcs
} // namespace graft
