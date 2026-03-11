#include "broker_deserializer.hpp"
#include "protocol/broker_message.hpp"


namespace chat::broker {

MessageDeserializer::MessageDeserializer(std::span<uint8_t> data)
: deserializer_(data) {
    valid_ = has_packet();
}

bool MessageDeserializer::valid()  const{
    return valid_;
}

std::unique_ptr<BrokerMessage> MessageDeserializer::get_message() {
    if(!valid_) return nullptr;
    uint8_t type;
    deserializer_.deserialize_numeric(type);
    //TODO
    switch((message_type)type) {
        case message_type::NEW_CHAT:
        case message_type::LOG_APPEND:
        case message_type::LOG_ACK:
        case message_type::LOG_COMMIT:
        case message_type::RETRANSMIT_REQ:
        case message_type::RETRANSMIT_MSG:
        case message_type::REQUEST_VOTE:
        case message_type::VOTE_ACK:
        case message_type::DISCOVERY:
        case message_type::MAP_SEND:
        case message_type::MAP_ACK:
        case message_type::BROKER_JOIN:
        case message_type::BROKER_LEAVE:
        case message_type::END_QUIESCENCE:

    }

    return nullptr;
}


}