#pragma once

/**
 * Class is a representation of another broker useful to store networking/location info,
 * used primarily to hold a mapping of the current brokers on each node to properly
 * handle elections.
 */
#include "message/Message.hpp"

class BrokerDescriptor
{ 
public:
    virtual uint64_t get_id() const = 0;
    virtual void send_message(const Message& message) const = 0;
};