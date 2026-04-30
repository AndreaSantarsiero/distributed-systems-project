#include <gtest/gtest.h>
#include "broker/protocol/broker_deserializer.hpp"
#include <cstdint>
#include <vector>

using namespace chat::broker;


// Function to test if deserializer handles exactly given bytes
static void test_invalid_buffer(std::vector<uint8_t>& buf) {
    MessageDeserializer des(std::span<uint8_t>(buf.data(), buf.size()));
    auto msg = des.get_message();
    EXPECT_EQ(msg, nullptr) << "Message should be null upon failure";
    EXPECT_FALSE(des.valid()) << "Deserializer should invalidate malformed packet";
}


TEST(DeserializerErrors, UnknownMessageType) {
    std::vector<uint8_t> buf = { 255 }; // message_type = 255 (does not exist)
    test_invalid_buffer(buf);
}

TEST(DeserializerErrors, EmptyPacket) {
    std::vector<uint8_t> buf; // 0 bytes
    test_invalid_buffer(buf);
}

TEST(DeserializerErrors, MapAckMessageTruncated) {
    // Requires type (1 byte) + uuid (8 bytes) = 9 bytes, but we provide only 5
    std::vector<uint8_t> buf(5, 0);
    buf[0] = static_cast<uint8_t>(message_type::MAP_ACK);
    test_invalid_buffer(buf);
}

TEST(DeserializerErrors, LogAppendMessageTruncated) {
    // Requires type(1) + leader_uuid(8) + current_epoch(8) + entries_size(2) = 19 bytes
    std::vector<uint8_t> buf(18, 0);
    buf[0] = static_cast<uint8_t>(message_type::LOG_APPEND);
    test_invalid_buffer(buf);
}

TEST(DeserializerErrors, LogAppendMessageUnderflowExposure) {
    // Requires header(27) + entry(33) = 60 bytes minimum, but we provide only 45
    std::vector<uint8_t> buf(45, 0);
    buf[0] = static_cast<uint8_t>(message_type::LOG_APPEND);
    buf[25] = 1; buf[26] = 0; // 1 entry
    test_invalid_buffer(buf);
}

TEST(DeserializerErrors, LogAppendMessageCorruptedEntries) {
    // Provide header + entries_size(1) but no entry data
    std::vector<uint8_t> buf(19, 0);
    buf[0] = static_cast<uint8_t>(message_type::LOG_APPEND);
    // entries_size (offset 17, 2 bytes) -> Set to 1
    buf[17] = 1; buf[18] = 0; 
    // It should expect 1 entry (epoch(8), index(8), len(2)...), but buffer ends
    test_invalid_buffer(buf);
}

TEST(DeserializerErrors, BrokerMapMessageTruncatedAddress) {
    // MAP_SEND requires type(1) + assigned(8) + leader(8) + epoch(8), + map_size(2) = 27 bytes
    std::vector<uint8_t> buf(27, 0);
    buf[0] = static_cast<uint8_t>(message_type::MAP_SEND);
    buf[25] = 1; buf[26] = 0; // map_size = 1
    
    // A descriptor requires uuid(8) + addr_len(2) = 10 bytes minimum
    // Let's provide 10 bytes but say addr_len is 5. Buffer ends before string bytes and port
    for (int i=0; i<10; ++i) buf.push_back(0); 
    buf[26+8] = 5; buf[17+9] = 0; // size of string=5
    test_invalid_buffer(buf);
}

TEST(DeserializerErrors, VoteAckMessageTruncated) {
    // Requires type(1) + uuid(8) + term(8) = 17 bytes
    std::vector<uint8_t> buf(16, 0);
    buf[0] = static_cast<uint8_t>(message_type::VOTE_ACK);
    test_invalid_buffer(buf);
}

TEST(DeserializerErrors, SendReqTruncatedString) {
    // Requires type(1) + uuid(8) + req(8) + last(8) + msg_len(2) = 27 bytes minimum
    std::vector<uint8_t> buf(27, 0);
    buf[0] = static_cast<uint8_t>(message_type::SEND_REQ);
    buf[25] = 5; buf[26] = 0; // claims 5 bytes for string
    test_invalid_buffer(buf); 
}

TEST(DeserializerErrors, ClientKeepAliveTruncated) {
    // Requires type(1) + uuid(8) + latest(8) = 17 bytes
    std::vector<uint8_t> buf(16, 0);
    buf[0] = static_cast<uint8_t>(message_type::CLIENT_KEEP_ALIVE);
    test_invalid_buffer(buf);
}

TEST(DeserializerErrors, ClientSendRequestTruncated) {
    // Requires type(1) + uuid(8) + req(8) + msg_len(2) = 19 bytes minimum
    std::vector<uint8_t> buf(19, 0);
    buf[0] = static_cast<uint8_t>(message_type::CLIENT_SEND_REQ);
    buf[17] = 10; buf[18] = 0; // claims 10 bytes for string, none provided
    test_invalid_buffer(buf);
}

TEST(DeserializerErrors, ClientDisconnectionTruncated) {
    // Requires type(1) + uuid(8) = 9 bytes
    std::vector<uint8_t> buf(8, 0);
    buf[0] = static_cast<uint8_t>(message_type::CLIENT_DISC_REQ);
    test_invalid_buffer(buf);
}
