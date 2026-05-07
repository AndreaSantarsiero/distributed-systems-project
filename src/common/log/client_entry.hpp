#ifndef UTILS_CLIENT_LOG_ENTRY_H
#define UTILS_CLIENT_LOG_ENTRY_H

#include "common/log/chat_message.hpp"

#include <cstdint>
#include <optional>

namespace chat::client {

using ClientEntryData = std::optional<ChatMessage>; 

class ClientEntry {
    public:
        enum class Type : uint8_t {
            MSG, 
            IGNORE,
        };

        ClientEntry() {};
        ClientEntry(uint64_t epoch, uint64_t index, ClientEntryData data);
        std::size_t serialized_size() const;
        uint64_t epoch() const;
        uint64_t index() const;
        Type type() const;
        ClientEntryData data() const;
    private:
        uint64_t epoch_;
        uint64_t index_;
        ClientEntryData data_;
};

} //namespace chat::client

#endif //UTILS_CLIENT_LOG_ENTRY_H