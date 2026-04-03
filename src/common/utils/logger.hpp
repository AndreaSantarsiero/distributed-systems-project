#ifndef UTILS_LOGGER_H
#define UTILS_LOGGER_H

#include <fstream>
#include <mutex>
#include <string>
#include <string_view>

namespace chat {

// enum class LogLevel : uint8_t {
//     DEBUG,
//     INFO,
//     WARN,
//     ERROR,
//     FATAL
// };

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
        operator std::string() const {
            switch(lvl_) {
                case DEBUG: return "[DEBUG] ";
                case INFO: return "[INFO] ";
                case WARN: return "[WARN] ";
                case ERROR: return "[ERROR] ";
                case FATAL: return "[FATAL] ";
            }
            return "";
        }

    private:
        Level lvl_;
};

class Logger {
    public:
        static Logger& get_or(LogLevel lvl = LogLevel::INFO);
        void log(LogLevel lvl, std::string_view msg);
        void set_log_file(std::string file_path);
        void set_lvl(LogLevel lvl);
        ~Logger();
    private:
        //Singleton
        explicit Logger(LogLevel lvl);
        static Logger* instance_;
        //Instance fields
        std::mutex mx_;
        std::ofstream log_file_;
        LogLevel lvl_;
};

} //namespace chat



#endif //UTILS_LOGGER_H