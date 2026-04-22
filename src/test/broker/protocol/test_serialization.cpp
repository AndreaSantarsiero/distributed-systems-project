#include <gtest/gtest.h>
#include "common/utils/serialization.hpp"
#include "common/protocol/broker_message.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace chat::broker {

// Test: single numeric serialize-deserialize round-trip
TEST(Serialization, SingleUint8RoundTrip) {
    std::vector<uint8_t> buf(64, 0);
    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t input = 42;
    out.serialize_numeric(input);

    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t output = 0;
    in.deserialize_numeric(output);
    EXPECT_EQ(output, 42);
}

TEST(Serialization, SingleUint64RoundTrip) {
    std::vector<uint8_t> buf(64, 0);
    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    uint64_t input = 0xDEADBEEFCAFEBABE;
    out.serialize_numeric(input);

    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    uint64_t output = 0;
    in.deserialize_numeric(output);
    EXPECT_EQ(output, input);
}


// Test: multiple consecutive numerics
TEST(Serialization, TwoConsecutiveUint64) {
    std::vector<uint8_t> buf(64, 0);
    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    uint64_t a = 111, b = 222;
    out.serialize_numeric(a);
    out.serialize_numeric(b);

    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    uint64_t ra = 0, rb = 0;
    in.deserialize_numeric(ra);
    in.deserialize_numeric(rb);
    EXPECT_EQ(ra, 111) << "First value should be 111";
    EXPECT_EQ(rb, 222) << "Second value corrupted — index_ not advancing?";
}

TEST(Serialization, ThreeConsecutiveMixedTypes) {
    std::vector<uint8_t> buf(64, 0);
    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t  a = 0xAB;
    uint64_t b = 0x1234567890ABCDEF;
    uint16_t c = 0xFFEE;
    out.serialize_numeric(a);
    out.serialize_numeric(b);
    out.serialize_numeric(c);

    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t  ra = 0;
    uint64_t rb = 0;
    uint16_t rc = 0;
    in.deserialize_numeric(ra);
    in.deserialize_numeric(rb);
    in.deserialize_numeric(rc);
    EXPECT_EQ(ra, a);
    EXPECT_EQ(rb, b) << "uint64 after uint8 corrupted — wrong offset";
    EXPECT_EQ(rc, c) << "uint16 after uint64 corrupted — wrong offset";
}


// Test: available() tracks remaining space correctly
TEST(Serialization, AvailableDecreasesOnWrite) {
    std::vector<uint8_t> buf(32, 0);
    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    EXPECT_EQ(out.available(), 32u);

    uint8_t x = 1;
    out.serialize_numeric(x);
    EXPECT_EQ(out.available(), 31u) << "available() should decrease by sizeof(uint8_t)";

    uint64_t y = 2;
    out.serialize_numeric(y);
    EXPECT_EQ(out.available(), 23u) << "available() should decrease by sizeof(uint64_t)";
}

TEST(Serialization, AvailableDecreasesOnRead) {
    std::vector<uint8_t> buf(32, 0);
    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    EXPECT_EQ(in.available(), 32u);

    uint8_t x;
    in.deserialize_numeric(x);
    EXPECT_EQ(in.available(), 31u) << "available() should decrease by sizeof(uint8_t)";

    uint64_t y;
    in.deserialize_numeric(y);
    EXPECT_EQ(in.available(), 23u) << "available() should decrease by sizeof(uint64_t)";
}


// Test: indexed (container) serialize/deserialize
TEST(Serialization, StringRoundTrip) {
    std::vector<uint8_t> buf(128, 0);
    std::string input = "Hello, world!";
    uint16_t len = input.size();

    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    out.serialize_numeric(len);
    out.serialize_indexed(input, len);

    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    uint16_t rlen = 0;
    in.deserialize_numeric(rlen);
    EXPECT_EQ(rlen, len);

    std::string output(rlen, '\0');
    in.deserialize_indexed(output, rlen);
    EXPECT_EQ(output, input);
}

TEST(Serialization, NumericThenStringThenNumeric) {
    std::vector<uint8_t> buf(256, 0);
    uint64_t a = 999;
    std::string s = "test_message";
    uint16_t slen = s.size();
    uint64_t b = 777;

    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    out.serialize_numeric(a);
    out.serialize_numeric(slen);
    out.serialize_indexed(s, slen);
    out.serialize_numeric(b);

    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    uint64_t ra = 0;
    in.deserialize_numeric(ra);
    uint16_t rslen = 0;
    in.deserialize_numeric(rslen);
    std::string rs(rslen, '\0');
    in.deserialize_indexed(rs, rslen);
    uint64_t rb = 0;
    in.deserialize_numeric(rb);

    EXPECT_EQ(ra, a);
    EXPECT_EQ(rs, s);
    EXPECT_EQ(rb, b) << "Value after string is corrupted — offsets broken";
}


// BrokerMessage specific serialization length tests

// Messages with no fields (just type byte)
TEST(Serialization, DiscoveryMessageSize) {
    DiscoveryMessage msg;
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    // Only type id (1 byte)
    EXPECT_EQ(written, 1u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::DISCOVERY));
}

TEST(Serialization, ClientConnectionRequestMessageSize) {
    ClientConnectionRequestMessage msg;
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    EXPECT_EQ(written, 1u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::CLIENT_CONN_REQ));
}


// Messages with a single uint64_t field: type(1) + field(8) = 9
TEST(Serialization, MapAckMessageSize) {
    MapAckMessage msg(42);
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    EXPECT_EQ(written, 9u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::MAP_ACK));
}

TEST(Serialization, BrokerLeaveMessageSize) {
    BrokerLeaveMessage msg(42);
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    EXPECT_EQ(written, 9u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::BROKER_LEAVE));
}

TEST(Serialization, EndQuiescenceMessageSize) {
    EndQuiescenceMessage msg(42);
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    EXPECT_EQ(written, 9u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::END_QUIESCENCE));
}

TEST(Serialization, ClientDisconnectionRequestMessageSize) {
    ClientDisconnectionRequestMessage msg(999);
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    EXPECT_EQ(written, 9u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::CLIENT_DISC_REQ));
}


// Messages with two uint64_t fields: type(1) + 2*field(8) = 17
TEST(Serialization, VoteAckMessageSize) {
    VoteAckMessage msg(10, 20);
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    EXPECT_EQ(written, 17u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::VOTE_ACK));
}

TEST(Serialization, ClientKeepAliveMessageSize) {
    ClientKeepAliveMessage msg(12345, 0, 999);
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    EXPECT_EQ(written, 17u+8u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::CLIENT_KEEP_ALIVE));
}


// Messages with three uint64_t fields: type(1) + 3*field(8) = 25
TEST(Serialization, LogAckMessageSize) {
    LogAckMessage msg(1, 5, 2, 3);
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    EXPECT_EQ(written, 33u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::LOG_ACK));
}

TEST(Serialization, LogCommitMessageSize) {
    LogCommitMessage msg(1, 2, 3);
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    EXPECT_EQ(written, 25u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::LOG_COMMIT));
}

TEST(Serialization, RetransmitRequestMessageSize) {
    RetransmitRequestMessage msg(1, 2, 3);
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    EXPECT_EQ(written, 25u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::RETRANSMIT_REQ));
}


// Messages with four uint64_t fields: type(1) + 4*field(8) = 33
TEST(Serialization, RequestVoteMessageSize) {
    RequestVoteMessage msg(5, 10, 15, 20);
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    EXPECT_EQ(written, 33u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::REQUEST_VOTE));
}


// Messages with string payload
TEST(Serialization, NewChatMessageSize) {
    SendReqMessage msg(42, 0, 0, "hello");
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    // Type(1) + uuid(8) + msg_len(2) + msg("hello", 5) = 16 bytes
    EXPECT_EQ(written, 32u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::SEND_REQ));
}

TEST(Serialization, ClientSendRequestMessageSize) {
    ClientSendRequestMessage msg(111, 222, "abc");
    std::vector<uint8_t> buf(64, 0);
    auto written = msg.serialize(buf);
    // Type(1) + uuid(8) + req_id(8) + msg_len(2) + msg("abc", 3) = 22 bytes
    EXPECT_EQ(written, 22u);
    EXPECT_EQ(buf[0], static_cast<uint8_t>(message_type::CLIENT_SEND_REQ));
}

}