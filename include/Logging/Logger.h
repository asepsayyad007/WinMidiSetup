#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <memory>
#include <chrono>
#include <sstream>
#include <fstream>
#include <functional>

namespace WinMidiSetup::Logging {

enum class LogLevel {
    Debug,
    Info,
    Warning,
    Error
};

struct LogEntry {
    LogLevel level;
    std::chrono::system_clock::time_point timestamp;
    std::string threadId;
    std::string message;
};

class Logger {
public:
    static Logger& Instance();

    void InitializeFileLogging(const std::string& customDir = "");
    std::string GetCurrentLogFilePath() const { return m_logFilePath; }

    void Log(LogLevel level, const std::string& message);
    void Debug(const std::string& message) { Log(LogLevel::Debug, message); }
    void Info(const std::string& message) { Log(LogLevel::Info, message); }
    void Warn(const std::string& message) { Log(LogLevel::Warning, message); }
    void Error(const std::string& message) { Log(LogLevel::Error, message); }

    std::vector<LogEntry> GetRecentLogs(size_t maxCount = 200);
    std::string ExportLogsToString();
    void Clear();

    void SetMinLevel(LogLevel level) { m_minLevel = level; }
    LogLevel GetMinLevel() const { return m_minLevel; }

    using LogCallback = std::function<void(const LogEntry&)>;
    void SetCallback(LogCallback callback) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_callback = callback;
    }

private:
    Logger();
    ~Logger();
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    std::mutex m_mutex;
    LogLevel m_minLevel = LogLevel::Debug;
    std::vector<LogEntry> m_entries;
    const size_t m_maxEntries = 1000;
    LogCallback m_callback = nullptr;

    std::ofstream m_fileStream;
    std::string m_logFilePath;
};

#define LOG_DEBUG(msg) do { std::ostringstream _ss; _ss << msg; ::WinMidiSetup::Logging::Logger::Instance().Debug(_ss.str()); } while(0)
#define LOG_INFO(msg)  do { std::ostringstream _ss; _ss << msg; ::WinMidiSetup::Logging::Logger::Instance().Info(_ss.str()); } while(0)
#define LOG_WARN(msg)  do { std::ostringstream _ss; _ss << msg; ::WinMidiSetup::Logging::Logger::Instance().Warn(_ss.str()); } while(0)
#define LOG_ERROR(msg) do { std::ostringstream _ss; _ss << msg; ::WinMidiSetup::Logging::Logger::Instance().Error(_ss.str()); } while(0)

} // namespace WinMidiSetup::Logging
