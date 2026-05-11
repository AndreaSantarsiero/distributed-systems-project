#include "client/protocol/client_deserializer.hpp"

#include "common/protocol/client_message.hpp"
#include "common/utils/serialization.hpp"

#include <cstddef>
#include <memory>
#include <optional>

namespace chat::client {

bool MessageDeserializer::deserialize_entry(ClientEntry& e) {
    if(deserializer_.available()<(sizeof(uint64_t)*2+sizeof(uint8_t))) return false;
    uint64_t epoch, index;                
    deserializer_.deserialize_numeric(epoch);
    deserializer_.deserialize_numeric(index);
    uint8_t type;
    deserializer_.deserialize_numeric(type);
    switch(static_cast<ClientEntry::Type>(type)){
        case ClientEntry::Type::MSG: {
            if(deserializer_.available()<(sizeof(uint64_t)*2+sizeof(uint16_t))) return false;
            uint64_t broker, client;
            deserializer_.deserialize_numeric(broker);
            deserializer_.deserialize_numeric(client);
            uint16_t len;
            deserializer_.deserialize_numeric(len);
            if(deserializer_.available()<(sizeof(std::string::value_type)*len)) return false;
            std::string msg(len, 0);
            deserializer_.deserialize_indexed(msg, len);
            e = ClientEntry(epoch, index, ChatMessage(msg, broker, client));
            break;
        }
        case ClientEntry::Type::IGNORE: {
            e = ClientEntry(epoch, index, std::nullopt);
            break;
        }
    }
    return true;
}

MessageDeserializer::MessageDeserializer(std::span<uint8_t> data)
: deserializer_(data), valid_(true) {
    valid_ = has_packet();
}

bool MessageDeserializer::valid()  const{
    return valid_;
}

std::unique_ptr<ClientMessage> MessageDeserializer::get_message() {
    if(!valid_) return nullptr;
    uint8_t type;
    deserializer_.deserialize_numeric(type);
    switch((message_type)type) {
        case message_type::CONN_ACK: {
            if(deserializer_.available()<(sizeof(uint64_t)*3)) return invalidate();
            uint64_t broker, uuid, index;
            deserializer_.deserialize_numeric(broker);
            deserializer_.deserialize_numeric(uuid);
            deserializer_.deserialize_numeric(index);
            auto res = std::make_unique<ConnectionAckMessage>(broker, uuid, index);
            return res;
        }
        case message_type::SEND_REQ_ACK: {
            if(deserializer_.available()<(sizeof(uint64_t)+sizeof(uint8_t))) return invalidate();
            uint64_t req_id;
            deserializer_.deserialize_numeric(req_id);
            uint8_t result;
            deserializer_.deserialize_numeric(result);
            auto res = std::make_unique<SendRequestAckMessage>(req_id, result);
            return res;
        }
        case message_type::COMMITTED_SINCE: {
            if(deserializer_.available()<(sizeof(uint64_t)+sizeof(uint16_t))) return invalidate();
            uint64_t latest_index, latest_acked;
            deserializer_.deserialize_numeric(latest_index);
            deserializer_.deserialize_numeric(latest_acked);
            uint16_t len;
            deserializer_.deserialize_numeric(len);
            std::vector<ClientEntry> uncommitted(len);
            for(auto& ref : uncommitted) {
                deserialize_entry(ref);
            }
            auto res = std::make_unique<CommittedSinceMessage>(latest_index, latest_acked, std::move(uncommitted));
            return res;
        }
        default: {
            valid_ = false;
            return nullptr;
        }
    }
    return nullptr;
}

std::nullptr_t MessageDeserializer::invalidate() {
    valid_ = false;
    return nullptr;
}

bool MessageDeserializer::has_packet() {
    return valid_ && deserializer_.available() > 0 ? true : false;
}

} //namespace chat::client