#include "broker/protocol/broker_deserializer.hpp"

#include "common/protocol/broker_message.hpp"
#include "common/utils/serialization.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace chat::broker {

bool MessageDeserializer::deserialize_entry(Entry& e) {
    if(deserializer_.available()<(sizeof(uint64_t)*4+sizeof(uint8_t))) return false;
    uint64_t epoch, index, uuid, req;                
    deserializer_.deserialize_numeric(epoch);
    deserializer_.deserialize_numeric(index);
    deserializer_.deserialize_numeric(uuid);
    deserializer_.deserialize_numeric(req);
    uint8_t type;
    deserializer_.deserialize_numeric(type);
    switch(static_cast<Entry::Type>(type)){
        case Entry::Type::MSG: {
            if(deserializer_.available()<(sizeof(uint64_t)*2+sizeof(uint16_t))) return false;
            uint64_t broker, client;
            deserializer_.deserialize_numeric(broker);
            deserializer_.deserialize_numeric(client);
            uint16_t str_len;
            deserializer_.deserialize_numeric(str_len);
            if(deserializer_.available()<(sizeof(std::string::value_type)*str_len)) return false;
            std::string str(str_len, 0);
            deserializer_.deserialize_indexed(str, str_len);
            e = Entry(epoch, index, uuid, req, ChatMessage(str, broker, client));
            break;
        }
        case Entry::Type::JOIN: {
            if(deserializer_.available()<(sizeof(uint64_t)+sizeof(uint16_t))) return false;
            uint64_t uuid;
            uint16_t addr_len;
            deserializer_.deserialize_numeric(uuid);
            deserializer_.deserialize_numeric(addr_len);
            if(deserializer_.available()<(sizeof(std::string::value_type)*addr_len+sizeof(uint16_t))) return false;
            std::string addr(addr_len, 0);
            deserializer_.deserialize_indexed(addr, addr_len);
            uint16_t port;
            deserializer_.deserialize_numeric(port);
            e = Entry(epoch, index, uuid, UINT64_MAX, NetDescriptor(uuid, addr, port));
            break;
        }
        case Entry::Type::LEAVE: { 
            if(deserializer_.available()<(sizeof(uint64_t))) return false;
            uint64_t uuid;
            deserializer_.deserialize_numeric(uuid);
            e = Entry(epoch, index, uuid, UINT64_MAX, uuid);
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

std::unique_ptr<BrokerMessage> MessageDeserializer::get_message() {
    if(!valid_) return nullptr;
    uint8_t type;
    deserializer_.deserialize_numeric(type);
    switch((message_type)type) {
        case message_type::SEND_REQ: {
            if(deserializer_.available()<(sizeof(uint64_t)*5+sizeof(uint16_t))) return invalidate();
            uint64_t uuid, req, last;
            deserializer_.deserialize_numeric(uuid);
            deserializer_.deserialize_numeric(req);
            deserializer_.deserialize_numeric(last);
            uint64_t broker, client;
            deserializer_.deserialize_numeric(broker);
            deserializer_.deserialize_numeric(client);
            uint16_t str_len;
            deserializer_.deserialize_numeric(str_len);
            if(deserializer_.available()<(sizeof(std::string::value_type)*str_len)) return invalidate();
            std::string str;
            str.resize(str_len);
            deserializer_.deserialize_indexed(str, str_len);
            valid_ = has_packet();
            auto res = std::make_unique<SendReqMessage>(uuid, req, last, ChatMessage(str, broker, client));
            return res;
        } break;
        case message_type::LOG_APPEND: {
            if(deserializer_.available()<(sizeof(uint64_t)*3 + sizeof(uint16_t))) return invalidate();
            uint64_t leader_uuid;
            deserializer_.deserialize_numeric(leader_uuid);
            uint64_t current, latest;
            deserializer_.deserialize_numeric(current);
            deserializer_.deserialize_numeric(latest);
            uint16_t log_len;
            deserializer_.deserialize_numeric(log_len);
            std::vector<Entry> to_append(log_len);
            for(auto& ref : to_append) {
                if(!deserialize_entry(ref)) return invalidate();
            }
            valid_ = has_packet();
            auto res = std::make_unique<LogAppendMessage>(leader_uuid, current, latest, std::move(to_append));
            return res;
        } break;
        case message_type::LOG_ACK: {
            if(deserializer_.available()<(sizeof(uint64_t)*4)) return invalidate();
            uint64_t uuid, last_acked, epoch, index;
            deserializer_.deserialize_numeric(uuid);
            deserializer_.deserialize_numeric(last_acked);
            deserializer_.deserialize_numeric(epoch);
            deserializer_.deserialize_numeric(index);
            valid_ = has_packet();
            auto res = std::make_unique<LogAckMessage>(uuid, last_acked, epoch, index);
            return res;
        } break;
        case message_type::ELECTION_KA: {
            if(deserializer_.available()<(sizeof(uint64_t)*1)) return invalidate();
            uint64_t uuid;
            deserializer_.deserialize_numeric(uuid);
            valid_ = has_packet();
            auto res = std::make_unique<ElectionKeepAliveMessage>(uuid);
            return res;
        } break;
        case message_type::LOG_COMMIT: {
            if(deserializer_.available()<(sizeof(uint64_t)*3)) return invalidate();
            uint64_t leader_uuid, epoch, index;
            deserializer_.deserialize_numeric(leader_uuid);
            deserializer_.deserialize_numeric(epoch);
            deserializer_.deserialize_numeric(index);
            valid_ = has_packet();
            auto res = std::make_unique<LogCommitMessage>(leader_uuid, epoch, index);
            return res;
        } break;
        case message_type::RETRANSMIT_REQ: {
            if(deserializer_.available()<(sizeof(uint64_t)*3)) return invalidate();
            uint64_t uuid, epoch, index;
            deserializer_.deserialize_numeric(uuid);
            deserializer_.deserialize_numeric(epoch);
            deserializer_.deserialize_numeric(index);
            valid_ = has_packet();
            auto res = std::make_unique<RetransmitRequestMessage>(uuid, epoch, index);
            return res;
        } break;
        case message_type::RETRANSMIT_MSG: {
            if(deserializer_.available()<(sizeof(uint64_t)+sizeof(uint16_t))) return invalidate();
            uint64_t leader_uuid;
            deserializer_.deserialize_numeric(leader_uuid);
            uint16_t vec_len;
            deserializer_.deserialize_numeric(vec_len);
            std::vector<Entry> retransmitted(vec_len);
            for(auto& ref : retransmitted) {
                if(!deserialize_entry(ref)) return invalidate();
            }
            valid_ = has_packet();
            auto res = std::make_unique<RetransmitMessage>(leader_uuid, std::move(retransmitted));
            return res;
        } break;
        case message_type::REQUEST_VOTE: {
            if(deserializer_.available()<(sizeof(uint64_t)*4)) return invalidate();
            uint64_t uuid, term, starting, index;
            deserializer_.deserialize_numeric(uuid);
            deserializer_.deserialize_numeric(term);
            deserializer_.deserialize_numeric(starting);
            deserializer_.deserialize_numeric(index);
            valid_ = has_packet();
            auto res = std::make_unique<RequestVoteMessage>(uuid, term, starting, index);
            return res;
        } break;
        case message_type::VOTE_ACK: {
            if(deserializer_.available()<(sizeof(uint64_t)*2)) return invalidate();
            uint64_t uuid, term;
            deserializer_.deserialize_numeric(uuid);
            deserializer_.deserialize_numeric(term);
            valid_ = has_packet();
            auto res = std::make_unique<VoteAckMessage>(uuid, term);
            return res;
        } break;
        case message_type::DISCOVERY: {
            valid_ = has_packet();
            auto res = std::make_unique<DiscoveryMessage>();
            return res;
        } break;
        case message_type::MAP_SEND: {
            if(deserializer_.available()<(sizeof(uint64_t)*3+sizeof(uint16_t))) return invalidate();
            uint64_t assigned, leader, epoch, starting;
            deserializer_.deserialize_numeric(assigned);
            deserializer_.deserialize_numeric(leader);
            deserializer_.deserialize_numeric(epoch);
            deserializer_.deserialize_numeric(starting);
            uint16_t map_size;
            deserializer_.deserialize_numeric(map_size);
            std::vector<NetDescriptor> map(map_size);
            for(auto& ref : map) {
                if(deserializer_.available()<(sizeof(uint64_t)+sizeof(uint16_t))) return invalidate();
                uint64_t uuid;
                uint16_t port;
                deserializer_.deserialize_numeric(uuid);
                uint16_t address_len;
                deserializer_.deserialize_numeric(address_len);
                if(deserializer_.available()<(sizeof(std::string::value_type)*address_len+sizeof(uint16_t))) return invalidate();
                std::string addr(address_len, 0);
                deserializer_.deserialize_indexed(addr, address_len);
                deserializer_.deserialize_numeric(port);
                ref = NetDescriptor(uuid, addr, port);
            }
            valid_ = has_packet();
            auto res = std::make_unique<BrokerMapMessage>(assigned, leader, epoch, starting, std::move(map));
            return res;
        } break;
        case message_type::BROKER_LEAVE: {
            if(deserializer_.available()<(sizeof(uint64_t))) return invalidate();
            uint64_t uuid;
            deserializer_.deserialize_numeric(uuid);
            valid_ = has_packet();
            auto res = std::make_unique<BrokerLeaveMessage>(uuid);
            return res;
        } break;
        case message_type::END_QUIESCENCE: {
            if(deserializer_.available()<(sizeof(uint64_t))) return invalidate();
            uint64_t epoch;
            deserializer_.deserialize_numeric(epoch);
            valid_ = has_packet();
            auto res = std::make_unique<EndQuiescenceMessage>(epoch);
            return res;
        } break;
        case message_type::CLIENT_CONN_REQ: {
            valid_ = has_packet();
            auto res = std::make_unique<ClientConnectionRequestMessage>();
            return res;
        } break;
        case message_type::CLIENT_KEEP_ALIVE: {
            if(deserializer_.available()<(sizeof(uint64_t)*2)) return invalidate();
            uint64_t uuid, req_id, latest;
            deserializer_.deserialize_numeric(uuid);
            deserializer_.deserialize_numeric(req_id);
            deserializer_.deserialize_numeric(latest);
            valid_ = has_packet();
            auto res = std::make_unique<ClientKeepAliveMessage>(uuid, req_id, latest);
            return res;
        } break;
        case message_type::CLIENT_SEND_REQ: {
            if(deserializer_.available()<(sizeof(uint64_t)*2+sizeof(uint16_t))) return invalidate();
            uint64_t uuid, req;
            deserializer_.deserialize_numeric(uuid);
            deserializer_.deserialize_numeric(req);
            uint16_t len;
            deserializer_.deserialize_numeric(len);
            if(deserializer_.available()<(sizeof(std::string::value_type)*len)) return invalidate();
            std::string str(len, 0);
            deserializer_.deserialize_indexed(str, len);
            valid_ = has_packet();
            auto res = std::make_unique<ClientSendRequestMessage>(uuid, req, str);
            return res;
        } break;
        case message_type::CLIENT_DISC_REQ: {
            if(deserializer_.available()<(sizeof(uint64_t))) return invalidate();
            uint64_t uuid;
            deserializer_.deserialize_numeric(uuid);
            valid_ = has_packet();
            auto res = std::make_unique<ClientDisconnectionRequestMessage>(uuid);
            return res;
        } break;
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

}