#include "logger.h"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <ctime>

namespace graft {

Logger& Logger::instance() {
    static Logger instance;
    return instance;
}

Logger::Logger() : min_level_(LogLevel::LevelDebug), console_enabled_(true) {}

void Logger::init(const std::string& log_file) {
    std::lock_guard<std::mutex> lock(mutex_);
    file_.open(log_file, std::ios::app);
    if (!file_.is_open()) {
        std::cerr << "Failed to open log file: " << log_file << std::endl;
    }
}

void Logger::set_level(LogLevel level) {
    min_level_ = level;
}

void Logger::set_console(bool enable) {
    console_enabled_ = enable;
}

void Logger::set_callback(LogCallback cb) {
    callback_ = cb;
}

Logger::~Logger() {
    if (file_.is_open()) {
        file_.flush();
        file_.close();
    }
}

std::string Logger::get_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;

    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << ms.count();
    return ss.str();
}

std::string Logger::level_to_string(LogLevel level) {
    switch (level) {
        case LogLevel::LevelDebug: return "DEBUG";
        case LogLevel::LevelInfo:  return "INFO ";
        case LogLevel::LevelWarn:  return "WARN ";
        case LogLevel::LevelError: return "ERROR";
        default: return "UNKN ";
    }
}

void Logger::write(LogLevel level, const std::string& msg) {
    if (level < min_level_) return;

    std::stringstream ss;
    ss << "[" << get_timestamp() << "] [" << level_to_string(level) << "] " << msg;

    std::string line = ss.str();

    std::lock_guard<std::mutex> lock(mutex_);

    if (console_enabled_) {
        if (level >= LogLevel::LevelError) {
            std::cerr << line << std::endl;
        } else {
            std::cout << line << std::endl;
        }
    }

    if (file_.is_open()) {
        file_ << line << std::endl;
        file_.flush();
    }

    if (callback_) {
        callback_(level, msg);
    }
}

void Logger::debug(const std::string& msg) {
    write(LogLevel::LevelDebug, msg);
}

void Logger::info(const std::string& msg) {
    write(LogLevel::LevelInfo, msg);
}

void Logger::warn(const std::string& msg) {
    write(LogLevel::LevelWarn, msg);
}

void Logger::error(const std::string& msg) {
    write(LogLevel::LevelError, msg);
}

void Logger::log(LogLevel level, const std::string& msg) {
    write(level, msg);
}

} // namespace graft
