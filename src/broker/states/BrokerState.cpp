#include "BrokerState.hpp"

BrokerState::BrokerState(std::unordered_map<uint64_t, BrokerDescriptor> current_brokers, uint64_t current_term, uint64_t current_leader)
: m_current_brokers(current_brokers), m_current_term(current_term), m_current_leader(current_leader) {}

uint64_t BrokerState::current_term() const
{
    return m_current_term;
}

uint64_t BrokerState::current_leader() const
{
    return m_current_leader;
}



