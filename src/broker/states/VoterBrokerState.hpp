#pragma once

#include "states/BrokerState.hpp"

class VoterBrokerState : public BrokerState
{
    VoterBrokerState(std::unordered_map<uint64_t, BrokerDescriptor> current_brokers, uint64_t current_term, uint64_t current_leader);
    BrokerState& timeout() override;
    BrokerState& handle(const RequestVoteMessage& vote) override;
};