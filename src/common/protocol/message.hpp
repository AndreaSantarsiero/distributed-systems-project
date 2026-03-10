#pragma once

#include <cstdint>
#include <vector>

namespace chat {

class Message {
    public:
        virtual std::vector<uint8_t> serialize() const = 0;
};

}