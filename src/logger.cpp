#include "dep_fixer/logger.hpp"
#include <ctime>
#include <algorithm>

namespace dep_fixer {

Logger& Logger::instance() {
    static Logger inst;
    return inst;
}

void Logger::setLogFile(const std::string& path) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (logFile_.is_open()) logFile_.close();
    logFile_.open(path, std::ios::app);
    if (!logFile_.is_open()) {
        std::cerr << "[Logger] Failed to open log file: " << path << "\n";
    }
}

void Logger::setLevel(LogLevel level) {
    std::lock_guard<std::mutex> lock(mutex_);
    minLevel_ = level;
}

void Logger::setConsoleOutput(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    consoleOutput_ = enabled;
}

void Logger::addCallback(LogCallback cb) {
    std::lock_guard<std::mutex> lock(mutex_);
    callbacks_.push_back(std::move(cb));
}

void Logger::log(LogLevel level, const std::string& message,
                 const std::string& file, int line) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (level < minLevel_) return;

    std::ostringstream oss;
    oss << "[" << timestamp() << "] [" << levelToString(level) << "] ";
    if (!file.empty()) oss << file << ":" << line << " - ";
    oss << message;
    const std::string formatted = oss.str();

    if (consoleOutput_) {
        auto& out = (level >= LogLevel::ERROR) ? std::cerr : std::cout;
        out << formatted << "\n";
    }
    if (logFile_.is_open()) {
        logFile_ << formatted << "\n";
        logFile_.flush();
    }
    for (auto& cb : callbacks_) {
        cb(level, message);
    }
}

std::string Logger::levelToString(LogLevel level) const {
    switch (level) {
        case LogLevel::DEBUG:   return "DEBUG";
        case LogLevel::INFO:    return "INFO ";
        case LogLevel::WARNING: return "WARN ";
        case LogLevel::ERROR:   return "ERROR";
        case LogLevel::FATAL:   return "FATAL";
    }
    return "?????";
}

std::string Logger::timestamp() const {
    auto now = std::chrono::system_clock::now();
    auto t   = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
    return buf;
}

} // namespace dep_fixer
