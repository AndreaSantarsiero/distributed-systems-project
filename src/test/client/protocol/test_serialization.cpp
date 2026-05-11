#include <gtest/gtest.h>
#include "common/protocol/client_message.hpp"
#include <vector>

namespace chat::client {

TEST(ClientSerialization, ConnectionAckMessage) {
    ConnectionAckMessage msg(10, 100, 200);
    std::vector<uint8_t> buf(128, 0);
    auto size = msg.serialize(buf);
    
    EXPECT_EQ(size, sizeof(uint8_t) + sizeof(uint64_t)*3);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::CONN_ACK));
}

TEST(ClientSerialization, SendRequestAckMessage) {
    SendRequestAckMessage msg(42, false);
    std::vector<uint8_t> buf(128, 0);
    auto size = msg.serialize(buf);
    
    EXPECT_EQ(size, sizeof(uint8_t) + sizeof(uint64_t) + sizeof(uint8_t));
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::SEND_REQ_ACK));
}

TEST(ClientSerialization, CommittedSinceMessageEmpty) {
    std::vector<ClientEntry> empty;
    CommittedSinceMessage msg(99, 1, std::move(empty));
    std::vector<uint8_t> buf(128, 0);
    auto size = msg.serialize(buf);
    
    EXPECT_EQ(size, sizeof(uint8_t) + sizeof(uint64_t) + sizeof(uint64_t) + sizeof(uint16_t));
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::COMMITTED_SINCE));
}

}