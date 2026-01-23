#pragma once

#include <cstdint>
#include <string>
#include <vector>



/**
 * @file types.hpp
 * @brief Common type definitions
 */
namespace types {

    /**
     * @brief Vector clock to track causal relationships
     */
    using VectorClock = std::vector<uint32_t>;
    
    /**
     * @brief Simple session identifier
     */
    using SessionId = std::string;
}