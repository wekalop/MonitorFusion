#pragma once

#include <Windows.h>
#include <string>
#include <mutex>
#include <sstream>
#include <fstream>
#include <chrono>
#include <filesystem>

namespace monitorfusion {

enum class LogLevel {
    Debug,
    Info,
    Warning,
    Error,
    Fatal
};

class Logger {
public:
    static Logger& Instance();

    void Init(const std::wstring& logPath = L"");
    void SetLevel(LogLevel level);
    
    template<typename... Args>
    void Log(LogLevel level, const char* format, Args... args) {
        if (level < m_minLevel) return;
        
        std::lock_guard<std::mutex> lock(m_mutex);
        
        auto now = std::chrono::system_clock::now();
        auto now_time_t = std::chrono::system_clock::to_time_t(now);
        auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        
        std::tm local_tm;
        localtime_s(&local_tm, &now_time_t);
        
        char timestamp[32];
        std::strftime(timestamp, sizeof(timestamp), "%H:%M:%S", &local_tm);
        
        char buffer[4096];
        snprintf(buffer, sizeof(buffer), format, args...);
        
        std::ostringstream oss;
        oss << "[" << timestamp << "." << std::setw(3) << std::setfill('0') << now_ms.count() << "]"
            << "[" << LevelToString(level) << "] "
            << buffer;
        
        std::string output = oss.str();
        
        if (m_fileStream.is_open()) {
            m_fileStream << output << std::endl;
            m_fileStream.flush();
        }
        
        OutputDebugStringA((output + "\n").c_str());
    }

private:
    Logger() = default;
    ~Logger();
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    static const char* LevelToString(LogLevel level);
    
    std::mutex m_mutex;
    std::ofstream m_fileStream;
    LogLevel m_minLevel = LogLevel::Debug;
};

#define MF_LOG_DEBUG(...)   monitorfusion::Logger::Instance().Log(monitorfusion::LogLevel::Debug, __VA_ARGS__)
#define MF_LOG_INFO(...)    monitorfusion::Logger::Instance().Log(monitorfusion::LogLevel::Info, __VA_ARGS__)
#define MF_LOG_WARN(...)    monitorfusion::Logger::Instance().Log(monitorfusion::LogLevel::Warning, __VA_ARGS__)
#define MF_LOG_ERROR(...)   monitorfusion::Logger::Instance().Log(monitorfusion::LogLevel::Error, __VA_ARGS__)
#define MF_LOG_FATAL(...)   monitorfusion::Logger::Instance().Log(monitorfusion::LogLevel::Fatal, __VA_ARGS__)

} // namespace monitorfusion
