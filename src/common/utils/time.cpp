#include <cstdint>
#include <chrono>
#include <string>
#include "time.hpp"



namespace utils::time {

    uint64_t now_ms() {
        return static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()
            ).count()
        );
    }


    
    LocalTime format_local_time(uint64_t unix_ms){
        std::time_t unix_sec = static_cast<std::time_t>(unix_ms / 1000);
        std::tm tm_res;
        localtime_r(&unix_sec, &tm_res);

        return LocalTime{
            static_cast<uint16_t>(tm_res.tm_year + 1900),
            static_cast<uint8_t>(tm_res.tm_mon + 1),
            static_cast<uint8_t>(tm_res.tm_mday),
            static_cast<uint8_t>(tm_res.tm_hour),
            static_cast<uint8_t>(tm_res.tm_min),
            static_cast<uint8_t>(tm_res.tm_sec)
        };
    }


    
    bool validate_local_time(const LocalTime& local_time) {
        // Basic range checks
        if (local_time.year < 1970) return false;
        if (local_time.month < 1 || local_time.month > 12) return false;
        if (local_time.day < 1 || local_time.day > 31) return false;
        if (local_time.hour > 23) return false;
        if (local_time.minute > 59) return false;
        if (local_time.second > 59) return false;

        // Month-specific day checks
        if (local_time.day == 31 and (local_time.month == 4 || local_time.month == 6 || 
                                      local_time.month == 9 || local_time.month == 11)) return false;
        if (local_time.month == 2) {
            bool is_leap = (local_time.year % 4 == 0 && local_time.year % 100 != 0) || (local_time.year % 400 == 0);
            if (local_time.day > (is_leap ? 29 : 28)) return false;
        }

        return true;
    }
};