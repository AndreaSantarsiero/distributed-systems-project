#pragma once

#include <string>
#include <nlohmann/json.hpp>



/**
 * @file codex.hpp
 * @brief Generic JSON serialization utility
 */
namespace codex {

    /**
     * @brief Encodes any structure supported by nlohmann/json into a JSON string
     * 
     * @tparam T The type of the message to encode
     * @param message The message object
     * @return std::string The resulting JSON string
     */
    template <typename T>
    std::string encode(const T& message) {
        nlohmann::json j = message;
        return j.dump();
    }

    
    /**
     * @brief Decodes a JSON string into a specific structure
     * 
     * @tparam T The type of the message to decode into
     * @param json_str The JSON string
     * @return T The decoded object
     */
    template <typename T>
    T decode(const std::string& json_str) {
        nlohmann::json j = nlohmann::json::parse(json_str);
        return j.get<T>();
    }
}