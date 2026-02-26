#pragma once

#include "states/BrokerState.hpp"
#include <unordered_map>

class CandidateBrokerState : public BrokerState
{
private:
    std::unordered_map<uint64_t, uint64_t> m_current_votes;
public:
    CandidateBrokerState(std::unordered_map<uint64_t, BrokerDescriptor> current_brokers, uint64_t current_term, uint64_t current_leader);
    BrokerState& timeout() override;
    BrokerState& handle(const RequestVoteMessage& vote) override;
};