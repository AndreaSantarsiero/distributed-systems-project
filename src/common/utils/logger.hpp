#ifndef UTILS_LOGGER_H
#define UTILS_LOGGER_H

#include <deque>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace chat {

class LogLevel
{
    public:
        enum Level : uint8_t
        {
            DEBUG,
            INFO,
            WARN,
            ERROR,
            FATAL
        };
        LogLevel() = default;
        constexpr LogLevel(Level lvl) : lvl_(lvl) {}
        constexpr operator Level() const { return lvl_; }
        explicit operator bool() const = delete;        
        operator std::string() const { return ""; }

    private:
        Level lvl_;
};

struct LogEntry {
    LogLevel::Level level;
    std::string     context;
    std::string     message;
};

class Logger {
    public:
        static Logger& get_or(LogLevel lvl = LogLevel::INFO);
        static void close();
        void log(LogLevel lvl, std::string_view msg, std::string_view context = "");
        void set_log_file(std::string file_path);
        void set_lvl(LogLevel lvl);
        std::vector<LogEntry> get_recent_logs() const;
        ~Logger() = default;
    private:
        static constexpr std::size_t MAX_RECENT = 500;
        //Singleton
        explicit Logger(LogLevel lvl);
        static std::unique_ptr<Logger> instance_;
        //Instance fields
        mutable std::mutex mx_;
        std::ofstream log_file_;
        LogLevel lvl_;
        std::deque<LogEntry> recent_logs_;
};

} //namespace chat



#endif //UTILS_LOGGER_H