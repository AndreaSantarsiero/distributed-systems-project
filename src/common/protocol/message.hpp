#pragma once

#include <cstdint>
#include <vector>

namespace chat {

class Message {
    public:
        virtual std::size_t serialize(std::vector<uint8_t>& buf) const = 0;
};

}