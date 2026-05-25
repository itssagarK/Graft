#ifndef GRAFT_SECURITY_LEDGER_H
#define GRAFT_SECURITY_LEDGER_H

#include <string>
#include <vector>
#include <deque>
#include <mutex>
#include <chrono>

namespace graft {
namespace auth {

struct LedgerEntry {
    std::string timestamp;
    std::string plugin;
    std::string method;
    std::string status; // "ALLOWED" or "DENIED"
    std::string details;
};

class SecurityLedger {
public:
    static SecurityLedger& instance() {
        static SecurityLedger inst;
        return inst;
    }

    void log(const std::string& plugin, const std::string& method, bool allowed, const std::string& details = "") {
        std::lock_guard<std::mutex> lock(mutex_);
        
        LedgerEntry entry;
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        char buf[32];
        strftime(buf, sizeof(buf), "%H:%M:%S", std::localtime(&time_t));
        
        entry.timestamp = buf;
        entry.plugin = plugin;
        entry.method = method;
        entry.status = allowed ? "ALLOWED" : "DENIED";
        entry.details = details;

        entries_.push_front(entry);
        if (entries_.size() > 100) entries_.pop_back();
    }

    std::vector<LedgerEntry> get_entries() {
        std::lock_guard<std::mutex> lock(mutex_);
        return std::vector<LedgerEntry>(entries_.begin(), entries_.end());
    }

private:
    SecurityLedger() = default;
    std::deque<LedgerEntry> entries_;
    std::mutex mutex_;
};

} // namespace auth
} // namespace graft

#endif
