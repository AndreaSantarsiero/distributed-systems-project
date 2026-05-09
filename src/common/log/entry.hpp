#ifndef UTILS_BROKER_LOG_ENTRY_H
#define UTILS_BROKER_LOG_ENTRY_H

#include "common/net/net_descriptor.hpp"
#include "common/log/chat_message.hpp"

#include <variant>

namespace chat::broker {

using EntryData = std::variant<ChatMessage, NetDescriptor, uint64_t>; 

class Entry {
    public:
        enum class Type : uint8_t {
            MSG, 
            JOIN, 
            LEAVE,
        };

        Entry() {};
        Entry(uint64_t epoch, uint64_t index, uint64_t sender, uint64_t req_id, EntryData data);
        ~Entry() = default;
        std::size_t serialized_size() const;
        uint64_t epoch() const;
        uint64_t index() const;
        uint64_t sender() const;
        uint64_t req_id() const;
        Type type() const;
        EntryData data() const;
    private:
        uint64_t epoch_;
        uint64_t index_;
        uint64_t sender_;
        uint64_t req_id_;
        EntryData data_;
};

} //namespace chat::broker

#endif //UTILS_BROKER_LOG_ENTRY_H