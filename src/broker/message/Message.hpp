#pragma once

#include <cstdint>
#include <vector>

class MessageHandler;

class Message
{
public:
    virtual const std::vector<uint8_t> serialize() const = 0;
    virtual void handle(MessageHandler& handler) const = 0;
};