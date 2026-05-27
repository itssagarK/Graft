#ifndef GRAFT_SECURITY_LEDGER_H
#define GRAFT_SECURITY_LEDGER_H

#include <string>
#include <vector>
#include <deque>
#include <mutex>
#include <chrono>

#include "hardware_guard.h"

namespace graft {
namespace auth {

struct LedgerEntry {
    std::string timestamp;
    std::string plugin;
    std::string method;
    std::string status; // "ALLOWED" or "DENIED"
    std::string details;
    std::string signature; // Hardware-bound signature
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

        // Sign the entry using hardware-bound key
        std::string data_to_sign = entry.timestamp + entry.plugin + entry.method + entry.status + entry.details;
        entry.signature = HardwareGuard::instance().sign(data_to_sign);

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
