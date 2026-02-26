#pragma once

#include "states/BrokerState.hpp"

class InitBrokerState : public BrokerState
{
public:
    InitBrokerState();
    BrokerState& timeout() override;
    BrokerState& handle(const RequestVoteMessage& vote) override;
};