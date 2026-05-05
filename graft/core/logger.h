#ifndef GRAFT_LOGGER_H
#define GRAFT_LOGGER_H

#include <string>
#include <fstream>
#include <mutex>
#include <memory>
#include <chrono>
#include <vector>
#include <functional>

namespace graft {

enum class LogLevel {
    LevelDebug = 0,
    LevelInfo = 1,
    LevelWarn = 2,
    LevelError = 3
};

class Logger {
public:
    static Logger& instance();

    void init(const std::string& log_file = "graft.log");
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

#define GLOG_DEBUG(msg) graft::Logger::instance().debug(msg)
#define GLOG_INFO(msg)  graft::Logger::instance().info(msg)
#define GLOG_WARN(msg)  graft::Logger::instance().warn(msg)
#define GLOG_ERROR(msg) graft::Logger::instance().error(msg)

} // namespace graft

#endif // GRAFT_LOGGER_H
