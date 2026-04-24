#include <gtest/gtest.h>
#include "client/protocol/client_deserializer.hpp"
#include <vector>

using namespace chat::client;

TEST(ClientDeserialization, InvalidId) {
    std::vector<uint8_t> buf = { 255, 0, 0, 0 }; // Unknown ID 255
    MessageDeserializer des(buf);
    EXPECT_EQ(des.get_message(), nullptr);
    EXPECT_FALSE(des.valid());
}

TEST(ClientDeserialization, TruncatedConnectionAckMessage) {
    std::vector<uint8_t> buf = { static_cast<uint8_t>(message_type::CONN_ACK), 1, 2, 3 }; // Too short
    MessageDeserializer des(buf);
    EXPECT_EQ(des.get_message(), nullptr);
    EXPECT_FALSE(des.valid());
}

TEST(ClientDeserialization, SendRequestAckMessageUnderflowExposure) {
    // Requires type(1) + req_id(8) + result(1) = 10 bytes minimum, but we provide only 9
    std::vector<uint8_t> buf(9, 0);
    buf[0] = static_cast<uint8_t>(message_type::SEND_REQ_ACK);
    
    MessageDeserializer des(buf);
    auto msg = des.get_message();
    EXPECT_EQ(msg, nullptr) << "Message should be null upon failure";
    EXPECT_FALSE(des.valid()) << "Deserializer should invalidate malformed packet";
}

TEST(ClientDeserialization, TruncatedSendRequestAckMessage) {
    std::vector<uint8_t> buf = { static_cast<uint8_t>(message_type::SEND_REQ_ACK), 1, 2, 3 }; // Too short
    MessageDeserializer des(buf);
    EXPECT_EQ(des.get_message(), nullptr);
    EXPECT_FALSE(des.valid());
}

TEST(ClientDeserialization, TruncatedCommittedSinceMessage) {
    std::vector<uint8_t> buf = { static_cast<uint8_t>(message_type::COMMITTED_SINCE), 1, 2, 3 }; // Too short
    MessageDeserializer des(buf);
    EXPECT_EQ(des.get_message(), nullptr);
    EXPECT_FALSE(des.valid());
}
