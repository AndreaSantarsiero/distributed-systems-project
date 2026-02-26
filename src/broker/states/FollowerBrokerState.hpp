#pragma once

#include "states/BrokerState.hpp"

class FollowerBrokerState : public BrokerState
{
private:

public:
    FollowerBrokerState(uint64_t current_term, uint64_t current_leader);
    BrokerState& timeout() override;
    BrokerState& handle(const RequestVoteMessage& vote) override;
};