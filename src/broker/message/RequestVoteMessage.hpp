#pragma once

#include "Message.hpp"
#include <cstddef>
#include <cstdint>

class RequestVoteMessage : public Message
{
private:
    uint64_t m_sender_id;
    uint64_t m_sender_term;
    uint64_t m_sender_index;
protected:
    virtual constexpr std::size_t _serialized_size() const override;
    
public:
    //Constructor
    RequestVoteMessage(uint64_t id, uint64_t current_term, uint64_t index);
    //Trivially copyable by value.
    RequestVoteMessage(const RequestVoteMessage& other) = default;
    RequestVoteMessage& operator=(const RequestVoteMessage& other) = default;
    //Getters
    uint64_t sender_id() const;
    uint64_t sender_term() const;
    uint64_t sender_index() const;
    //Interface methods
    const std::vector<uint8_t> serialize() const override;
};