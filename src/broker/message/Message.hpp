#pragma once

#include <cstdint>
#include <vector>

class MessageHandler;

class Message
{
protected:
    virtual constexpr std::size_t _serialized_size() const = 0;
public:
    virtual const std::vector<uint8_t> serialize() const = 0;
    virtual void handle(MessageHandler& handler) const = 0;
};