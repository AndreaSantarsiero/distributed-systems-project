#pragma once

#include "message/RequestVoteMessage.hpp"
#include "BrokerDescriptor.hpp"

#include <unordered_map>

class BrokerState
{
private:
    std::unordered_map<uint64_t, BrokerDescriptor> m_current_brokers;
    uint64_t m_current_term;
    uint64_t m_current_leader;
protected:
    BrokerState(std::unordered_map<uint64_t, BrokerDescriptor> current_brokers, uint64_t current_term, uint64_t current_leader);
    /*TODO protected descriptor get/set functions for discovery and message sending*/
public:
    BrokerState(const BrokerState &) = delete;
    BrokerState &operator=(const BrokerState &) = delete;
    //Network Structure
    uint64_t current_term() const;
    uint64_t current_leader() const;
    //Election.
    virtual BrokerState& timeout() = 0;
    virtual BrokerState& handle(const RequestVoteMessage& vote) = 0;
    //Discovery
    /*TODO*/
};
