#pragma once

#include "message/RequestVoteMessage.hpp"
RequestVoteMessage::RequestVoteMessage(uint64_t id, uint64_t current_term, uint64_t index)
: m_sender_id(id), m_sender_term(current_term), m_sender_index(index) {}

//Getters
uint64_t RequestVoteMessage::sender_id() const 
{
    return m_sender_id;
}

uint64_t RequestVoteMessage::sender_term() const 
{
    return m_sender_term;
}

uint64_t RequestVoteMessage::sender_index() const 
{
    return m_sender_index;
}

constexpr std::size_t RequestVoteMessage::_serialized_size() const
{
    return sizeof(m_sender_id) + sizeof(m_sender_index) + sizeof(m_sender_term);
}

const std::vector<uint8_t> RequestVoteMessage::serialize() const 
{
    std::vector<uint8_t> result(_serialized_size());
    /*
    TODO implement serialization.
    */
    return result;
}