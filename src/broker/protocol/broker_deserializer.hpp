#ifndef BROKER_DESERIALIZER_H
#define BROKER_DESERIALIZER_H

#include <cstddef>
#include <memory>
#include <span>

#include "common/utils/serialization.hpp"
#include "broker/protocol/broker_message.hpp"

namespace chat::broker {

class MessageDeserializer {
    public:
        MessageDeserializer(std::span<uint8_t> serialized);
        bool valid() const;
        std::unique_ptr<BrokerMessage> get_message();
    private:
        bool deserialize_entry(Entry& e);
        std::nullptr_t invalidate();
        bool has_packet();
        SerializedIStream deserializer_;
        bool valid_;
}; 

} //namespace chat::broker

#endif //BROKER_DESERIALIZER_H