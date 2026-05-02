#ifndef VELA_LOGGER_H
#define VELA_LOGGER_H

#include <string>
#include <fstream>
#include <mutex>
#include <memory>
#include <chrono>
#include <vector>
#include <functional>

namespace vela {

enum class LogLevel {
    DEBUG = 0,
    INFO = 1,
    WARN = 2,
    ERROR = 3
};

class Logger {
public:
    static Logger& instance();

    void init(const std::string& log_file = "vela.log");
    void set_level(LogLevel level);
    void set_console(bool enable);

    void debug(const std::string& msg);
    void info(const std::string& msg);
    void warn(const std::string& msg);
    void error(const std::string& msg);

    void log(LogLevel level, const std::string& msg);

    using LogCallback = std::function<void(LogLevel, const std::string&)>;
    void set_callback(LogCallback cb);

    ~Logger();

private:
    Logger();
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void write(LogLevel level, const std::string& msg);
    std::string level_to_string(LogLevel level);
    std::string get_timestamp();

    LogLevel min_level_;
    bool console_enabled_;
    std::ofstream file_;
    std::mutex mutex_;
    LogCallback callback_;
};

#define VELA_LOG_DEBUG(msg) vela::Logger::instance().debug(msg)
#define VELA_LOG_INFO(msg) vela::Logger::instance().info(msg)
#define VELA_LOG_WARN(msg) vela::Logger::instance().warn(msg)
#define VELA_LOG_ERROR(msg) vela::Logger::instance().error(msg)

} // namespace vela