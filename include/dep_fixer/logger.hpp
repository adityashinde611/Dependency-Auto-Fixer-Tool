#pragma once

#include <string>
#include <fstream>
#include <mutex>
#include <sstream>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <functional>

namespace dep_fixer {

enum class LogLevel { DEBUG, INFO, WARNING, ERROR, FATAL };

class Logger {
public:
    static Logger& instance();

    void setLogFile(const std::string& path);
    void setLevel(LogLevel level);
    void setConsoleOutput(bool enabled);

    void log(LogLevel level, const std::string& message,
             const std::string& file = "", int line = 0);

    // Convenience wrappers
    void debug(const std::string& msg)   { log(LogLevel::DEBUG,   msg); }
    void info(const std::string& msg)    { log(LogLevel::INFO,    msg); }
    void warning(const std::string& msg) { log(LogLevel::WARNING, msg); }
    void error(const std::string& msg)   { log(LogLevel::ERROR,   msg); }
    void fatal(const std::string& msg)   { log(LogLevel::FATAL,   msg); }

    // Subscribe to log events (for testing / UI hooks)
    using LogCallback = std::function<void(LogLevel, const std::string&)>;
    void addCallback(LogCallback cb);

private:
    Logger() = default;
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    std::string levelToString(LogLevel level) const;
    std::string timestamp() const;

    std::ofstream   logFile_;
    LogLevel        minLevel_{LogLevel::DEBUG};
    bool            consoleOutput_{true};
    std::mutex      mutex_;
    std::vector<LogCallback> callbacks_;
};

// Convenience macros
#define LOG_DEBUG(msg)   dep_fixer::Logger::instance().debug(msg)
#define LOG_INFO(msg)    dep_fixer::Logger::instance().info(msg)
#define LOG_WARN(msg)    dep_fixer::Logger::instance().warning(msg)
#define LOG_ERROR(msg)   dep_fixer::Logger::instance().error(msg)
#define LOG_FATAL(msg)   dep_fixer::Logger::instance().fatal(msg)

} // namespace dep_fixer
