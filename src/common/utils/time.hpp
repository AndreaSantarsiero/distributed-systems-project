#pragma once

#include <cstdint>



/**
 * @file time.hpp
 * @brief Utility functions for time handling
 */
namespace utils::time {

    /**
     * @brief Structure to represent local time
     */
    struct LocalTime {
        uint16_t year;      // 1970+
        uint8_t month;      // 1-12
        uint8_t day;        // 1-31
        uint8_t hour;       // 0-23
        uint8_t minute;     // 0-59
        uint8_t second;     // 0-59
    };


    /**
     * @brief Get the current time in milliseconds since epoch
     * 
     * @return uint64_t Current time in milliseconds
     */
    uint64_t now_ms();


    /**
     * @brief Convert a Unix timestamp in milliseconds to a LocalTime structure
     * 
     * @param unix_ms Unix timestamp in milliseconds
     * @return LocalTime Corresponding local time representation
     */
    LocalTime to_local_time(uint64_t unix_ms);


    /**
     * @brief Validate the fields of a LocalTime structure
     * 
     * @param local_time LocalTime structure to validate
     * @return true if valid, false otherwise
     */
    bool validate_local_time(const LocalTime& local_time);
}