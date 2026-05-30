#include "Logger.h"
#include <iomanip>
#include <ctime>

namespace monitorfusion {

Logger& Logger::Instance() {
    static Logger instance;
    return instance;
}

void Logger::Init(const std::wstring& logPath) {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    
    std::filesystem::path path;
    if (logPath.empty()) {
        path = std::filesystem::path(exePath).parent_path() / L"MonitorFusion.log";
    } else {
        path = logPath;
    }
    
    m_fileStream.open(path);
    if (m_fileStream.is_open()) {
        std::string msg = "Logger initialized, log file: " + path.string() + "\n";
        OutputDebugStringA(msg.c_str());
    }
}

void Logger::SetLevel(LogLevel level) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_minLevel = level;
}

Logger::~Logger() {
    if (m_fileStream.is_open()) {
        m_fileStream.close();
    }
}

const char* Logger::LevelToString(LogLevel level) {
    switch (level) {
        case LogLevel::Debug:   return "DEBUG";
        case LogLevel::Info:    return "INFO ";
        case LogLevel::Warning: return "WARN ";
        case LogLevel::Error:   return "ERROR";
        case LogLevel::Fatal:   return "FATAL";
        default:                return "?????";
    }
}

} // namespace monitorfusion
