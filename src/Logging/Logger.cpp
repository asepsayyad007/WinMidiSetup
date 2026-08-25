#include "Logging/Logger.h"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <thread>
#include <filesystem>
#include <windows.h>
#include <shlobj.h>

namespace WinMidiSetup::Logging {

static LONG WINAPI GlobalCrashHandler(EXCEPTION_POINTERS* pExInfo) {
    std::ostringstream ss;
    ss << "\n======================================================================\n"
       << "  FATAL UNHANDLED EXCEPTION / CRASH DETECTED\n"
       << "======================================================================\n";
    if (pExInfo && pExInfo->ExceptionRecord) {
        ss << " Exception Code: 0x" << std::hex << pExInfo->ExceptionRecord->ExceptionCode << std::dec << "\n"
           << " Exception Flags: 0x" << std::hex << pExInfo->ExceptionRecord->ExceptionFlags << std::dec << "\n"
           << " Faulting Address: 0x" << pExInfo->ExceptionRecord->ExceptionAddress << "\n";
    }
    ss << "======================================================================\n";

    std::string crashStr = ss.str();
    Logger::Instance().Error(crashStr);

    std::string logPath = Logger::Instance().GetCurrentLogFilePath();
    std::wstring wMsg = L"A critical error occurred in WinMidiSetup.\nA log file was generated at:\n" + 
                        std::wstring(logPath.begin(), logPath.end());
    MessageBoxW(nullptr, wMsg.c_str(), L"WinMidiSetup Crash Report", MB_OK | MB_ICONERROR);

    return EXCEPTION_CONTINUE_SEARCH;
}

Logger::Logger() {
    SetUnhandledExceptionFilter(GlobalCrashHandler);
    InitializeFileLogging();
}

Logger::~Logger() {
    if (m_fileStream.is_open()) {
        m_fileStream.flush();
        m_fileStream.close();
    }
}

Logger& Logger::Instance() {
    static Logger s_instance;
    return s_instance;
}

void Logger::InitializeFileLogging(const std::string& customDir) {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_fileStream.is_open()) {
        m_fileStream.flush();
        m_fileStream.close();
    }

    std::string logDir = customDir;
    if (logDir.empty()) {
        // Try local logs folder first, or AppData/WinMidiSetup/logs
        logDir = "logs";
    }

    try {
        std::filesystem::create_directories(logDir);
    } catch (...) {
        // Fallback to temp directory
        char tempPath[MAX_PATH];
        GetTempPathA(MAX_PATH, tempPath);
        logDir = std::string(tempPath) + "WinMidiSetupLogs";
        std::filesystem::create_directories(logDir);
    }

    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::tm timeInfo{};
    localtime_s(&timeInfo, &in_time_t);

    std::ostringstream fn;
    fn << logDir << "/winmidisetup_"
       << std::put_time(&timeInfo, "%Y-%m-%d_%H-%M-%S")
       << ".log";

    m_logFilePath = fn.str();
    m_fileStream.open(m_logFilePath, std::ios::out | std::ios::app);

    if (m_fileStream.is_open()) {
        m_fileStream << "======================================================================\n"
                     << "  WinMidiSetup Diagnostic Execution Log\n"
                     << "  Started: " << std::put_time(&timeInfo, "%Y-%m-%d %H:%M:%S") << "\n"
                     << "  Log File: " << m_logFilePath << "\n"
                     << "======================================================================\n\n"
                     << std::flush;
    }
}

void Logger::Log(LogLevel level, const std::string& message) {
    if (level < m_minLevel) return;

    auto now = std::chrono::system_clock::now();
    std::stringstream tidStream;
    tidStream << std::this_thread::get_id();
    std::string tid = tidStream.str();

    LogEntry entry{level, now, tid, message};
    LogCallback cb = nullptr;

    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;
    std::tm timeInfo{};
    localtime_s(&timeInfo, &in_time_t);

    const char* levelStr = "INFO";
    switch (level) {
        case LogLevel::Debug:   levelStr = "DEBUG"; break;
        case LogLevel::Info:    levelStr = "INFO "; break;
        case LogLevel::Warning: levelStr = "WARN "; break;
        case LogLevel::Error:   levelStr = "ERROR"; break;
    }

    std::ostringstream out;
    out << std::put_time(&timeInfo, "%Y-%m-%d %H:%M:%S")
        << '.' << std::setfill('0') << std::setw(3) << ms.count()
        << " [" << levelStr << "] [T:" << tid << "] " << message << "\n";

    std::string formatted = out.str();

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_entries.push_back(entry);
        if (m_entries.size() > m_maxEntries) {
            m_entries.erase(m_entries.begin(), m_entries.begin() + (m_entries.size() - m_maxEntries));
        }
        if (m_fileStream.is_open()) {
            m_fileStream << formatted << std::flush;
        }
        cb = m_callback;
    }

    std::cout << formatted << std::flush;
    OutputDebugStringA(formatted.c_str());

    if (cb) {
        cb(entry);
    }
}

std::vector<LogEntry> Logger::GetRecentLogs(size_t maxCount) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_entries.size() <= maxCount) {
        return m_entries;
    }
    return std::vector<LogEntry>(m_entries.end() - maxCount, m_entries.end());
}

std::string Logger::ExportLogsToString() {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::ostringstream ss;
    for (const auto& entry : m_entries) {
        auto in_time_t = std::chrono::system_clock::to_time_t(entry.timestamp);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(entry.timestamp.time_since_epoch()) % 1000;
        std::tm timeInfo{};
        localtime_s(&timeInfo, &in_time_t);

        const char* levelStr = "INFO";
        switch (entry.level) {
            case LogLevel::Debug:   levelStr = "DEBUG"; break;
            case LogLevel::Info:    levelStr = "INFO "; break;
            case LogLevel::Warning: levelStr = "WARN "; break;
            case LogLevel::Error:   levelStr = "ERROR"; break;
        }

        ss << std::put_time(&timeInfo, "%Y-%m-%d %H:%M:%S")
           << '.' << std::setfill('0') << std::setw(3) << ms.count()
           << " [" << levelStr << "] [T:" << entry.threadId << "] " << entry.message << "\r\n";
    }
    return ss.str();
}

void Logger::Clear() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_entries.clear();
}

} // namespace WinMidiSetup::Logging
