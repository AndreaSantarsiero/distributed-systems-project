#ifndef CLIENT_MESSAGE_DESERIALIZER_H
#define CLIENT_MESSAGE_DESERIALIZER_H

#include "client/protocol/client_message.hpp"
#include "common/utils/serialization.hpp"

#include <cstdint>
#include <memory>
#include <span>

namespace chat::client {

class MessageDeserializer {
    public:
        MessageDeserializer(std::span<uint8_t> serialized);
        bool valid() const;
        std::unique_ptr<ClientMessage> get_message();
    private:
        bool deserialize_entry(ClientEntry& e);
        std::nullptr_t invalidate();
        bool has_packet();
        SerializedIStream deserializer_;
        bool valid_;
}; 

} //namespace chat::client

#endif //CLIENT_MESSAGE_DESERIALIZER_H