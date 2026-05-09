#ifndef UTILS_CHAT_MESSAGE_H
#define UTILS_CHAT_MESSAGE_H

#include <cstdint>
#include <string>
namespace chat {

class ChatMessage {
    public:
        ChatMessage() = default;
        ChatMessage(std::string message, uint64_t broker, uint64_t client);
        std::pair<uint64_t, uint64_t> sender() const;
        const std::string& message() const;
        ~ChatMessage() = default;
    private:
        std::string message_;
        std::pair<uint64_t, uint64_t> client_;
};

} //namespace chat

#endif //UTILS_CHAT_MESSAGE_H