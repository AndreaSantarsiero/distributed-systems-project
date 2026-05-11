#include <gtest/gtest.h>

#include "common/protocol/broker_message.hpp"
#include "broker/protocol/broker_deserializer.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace chat::broker {


// Serialize a message into a buffer, then deserialize and return the result
static std::unique_ptr<BrokerMessage> round_trip(const BrokerMessage& msg) {
    std::vector<uint8_t> buf(4096, 0);
    auto written = msg.serialize(buf);
    EXPECT_GT(written, 0u) << "Serialization should write at least 1 byte (type id)";
    
    auto span = std::span<uint8_t>(buf.data(), written);
    MessageDeserializer des(span);
    EXPECT_TRUE(des.valid()) << "Deserializer should recognize the message";
    return des.get_message();
}


// Simplest message (just a type byte)
TEST(MessageRoundTrip, DiscoveryMessage) {
    DiscoveryMessage original;
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    // The only check is that deserialization succeeds — no fields to verify
    auto* casted = dynamic_cast<DiscoveryMessage*>(result.get());
    EXPECT_NE(casted, nullptr) << "Should deserialize as DiscoveryMessage";
}

TEST(MessageRoundTrip, BrokerLeaveMessage) {
    BrokerLeaveMessage original(99);
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<BrokerLeaveMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->uuid(), 99u);
}

TEST(MessageRoundTrip, EndQuiescenceMessage) {
    EndQuiescenceMessage original(42);
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<EndQuiescenceMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->epoch(), 42u);
}


// Messages with multiple numeric fields
TEST(MessageRoundTrip, VoteAckMessage) {
    VoteAckMessage original(10, 20);
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<VoteAckMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->uuid(), 10u);
    EXPECT_EQ(casted->term(), 20u) << "Second field corrupted — serialization offset bug?";
}

TEST(MessageRoundTrip, LogAckMessage) {
    LogAckMessage original(100, 0, 200, 300);
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<LogAckMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->uuid(), 100u);
    EXPECT_EQ(casted->last_acked(), 0u);
    EXPECT_EQ(casted->epoch(), 200u);
    EXPECT_EQ(casted->index(), 300u);
}

TEST(MessageRoundTrip, ElectionKeepAliveMessage) {
    ElectionKeepAliveMessage original(101);
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<ElectionKeepAliveMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->uuid(), 101u);
}

TEST(MessageRoundTrip, LogCommitMessage) {
    LogCommitMessage original(1, 2, 3);
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<LogCommitMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->leader_uuid(), 1u);
    EXPECT_EQ(casted->epoch(), 2u);
    EXPECT_EQ(casted->index(), 3u);
}

TEST(MessageRoundTrip, RetransmitRequestMessage) {
    RetransmitRequestMessage original(11, 22, 33);
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<RetransmitRequestMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->uuid(), 11u);
    EXPECT_EQ(casted->epoch(), 22u);
    EXPECT_EQ(casted->index(), 33u);
}

TEST(MessageRoundTrip, RequestVoteMessage) {
    RequestVoteMessage original(5, 10, 15, 20);
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<RequestVoteMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->uuid(), 5u);
    EXPECT_EQ(casted->term(), 10u);
    EXPECT_EQ(casted->starting_index(), 15u);
    EXPECT_EQ(casted->log_index(), 20u);
}


// Messages with string fields
TEST(MessageRoundTrip, NewChatMessage) {
    SendReqMessage original(42, 0, 0, ChatMessage("Hello, distributed world!", 0, 1));
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<SendReqMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->uuid(), 42u);
    EXPECT_EQ(casted->msg().message(), "Hello, distributed world!");
    EXPECT_EQ(casted->msg().sender().first, 0);
    EXPECT_EQ(casted->msg().sender().second, 1);
}


// Messages with vector<Entry> payload
TEST(MessageRoundTrip, LogAppendMessageEmpty) {
    std::vector<Entry> empty;
    LogAppendMessage original(1, 5, 2, std::move(empty));
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<LogAppendMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->leader_uuid(), 1u);
    EXPECT_EQ(casted->current_epoch(), 5u);
    EXPECT_EQ(casted->latest_committed(), 2u);
    EXPECT_TRUE(casted->to_append().empty());
}

TEST(MessageRoundTrip, LogAppendMessageWithEntries) {
    std::vector<Entry> entries;
    entries.emplace_back(0, 0, 0, 0, ChatMessage("first", 0, 1));
    entries.emplace_back(0, 1, 0, 0, ChatMessage("second", 1, 2));
    entries.emplace_back(1, 0, 0, 0, ChatMessage("third", 2, 3));

    LogAppendMessage original(99, 1, 2, std::move(entries));
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<LogAppendMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->leader_uuid(), 99u);
    EXPECT_EQ(casted->current_epoch(), 1u);
    EXPECT_EQ(casted->latest_committed(), 2u);

    const auto& re = casted->to_append();
    ASSERT_EQ(re.size(), 3u);
    EXPECT_EQ(re[0].epoch(), 0u);
    EXPECT_EQ(re[0].index(), 0u);
    auto data0 = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(re[0].data());
    EXPECT_EQ(data0.message(), "first");
    EXPECT_EQ(data0.sender().first, 0);
    EXPECT_EQ(data0.sender().second, 1);
    EXPECT_EQ(re[1].epoch(), 0u);
    EXPECT_EQ(re[1].index(), 1u);
    auto data1 = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(re[1].data());
    EXPECT_EQ(data1.message(), "second");
    EXPECT_EQ(data1.sender().first, 1);
    EXPECT_EQ(data1.sender().second, 2);
    EXPECT_EQ(re[2].epoch(), 1u);
    EXPECT_EQ(re[2].index(), 0u);
    auto data2 = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(re[2].data());
    EXPECT_EQ(data2.message(), "third");
    EXPECT_EQ(data2.sender().first, 2);
    EXPECT_EQ(data2.sender().second, 3);
}

TEST(MessageRoundTrip, RetransmitMessageWithEntries) {
    std::vector<Entry> entries;
    entries.emplace_back(2, 5, 0, 0, ChatMessage("retransmitted", 0 , 1));

    RetransmitMessage original(77, std::move(entries));
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<RetransmitMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->leader_uuid(), 77u);

    const auto& re = casted->retransmitted();
    ASSERT_EQ(re.size(), 1u);
    EXPECT_EQ(re[0].epoch(), 2u);
    EXPECT_EQ(re[0].index(), 5u);
    auto data = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(re[0].data());
    EXPECT_EQ(data.message(), "retransmitted");
}


// Messages with vector<NetDescriptor> payload
TEST(MessageRoundTrip, BrokerMapMessage) {
    std::vector<NetDescriptor> descriptors;
    descriptors.emplace_back(1, "10.0.0.1", 5000);
    descriptors.emplace_back(2, "10.0.0.2", 5001);

    BrokerMapMessage original(99, 1, 2, 1, std::move(descriptors));
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<BrokerMapMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->assigned(), 99u);
    EXPECT_EQ(casted->leader(), 1u);
    EXPECT_EQ(casted->epoch(), 2u);
    EXPECT_EQ(casted->starting(), 1u);

    const auto& map = casted->map();
    ASSERT_EQ(map.size(), 2u);
    EXPECT_EQ(map[0].uuid(), 1u);
    EXPECT_EQ(map[0].address(), "10.0.0.1");
    EXPECT_EQ(map[0].port(), 5000);
    EXPECT_EQ(map[1].uuid(), 2u);
    EXPECT_EQ(map[1].address(), "10.0.0.2");
    EXPECT_EQ(map[1].port(), 5001);
}

TEST(MessageRoundTrip, LogSerializeJoin) {
    std::vector<Entry> e{Entry(4, 5, 0, 0, NetDescriptor(10, "WOW", 25565))};
    LogAppendMessage original(2, 3, 4, std::move(e));
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<LogAppendMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->leader_uuid(), 2u);
    EXPECT_EQ(casted->current_epoch(), 3u);
    EXPECT_EQ(casted->latest_committed(), 4u);
    auto entry = casted->to_append();
    EXPECT_EQ(entry[0].epoch(), 4);
    EXPECT_EQ(entry[0].index(), 5);
    auto data = std::get<(uint8_t)Entry::Type::JOIN>(entry[0].data());
    auto mock = NetDescriptor(10, "WOW", 25565);
    EXPECT_EQ(data.address(), mock.address());
    EXPECT_EQ(data.port(), mock.port());
    EXPECT_EQ(data.uuid(), mock.uuid());
}

TEST(MessageRoundTrip, LogSerializeLeave) {
    std::vector<Entry> e{Entry(4, 5, 0, 0, (uint64_t)1001)};
    LogAppendMessage original(2, 3, 5, std::move(e));
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<LogAppendMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->leader_uuid(), 2u);
    EXPECT_EQ(casted->current_epoch(), 3u);
    EXPECT_EQ(casted->latest_committed(), 5u);
    auto entry = casted->to_append();
    EXPECT_EQ(entry[0].epoch(), 4);
    EXPECT_EQ(entry[0].index(), 5);
    auto data = std::get<(uint8_t)Entry::Type::LEAVE>(entry[0].data());
    auto mock = 1001u;
    EXPECT_EQ(data, mock);
}


// Edge case: empty string
TEST(MessageRoundTrip, NewChatMessageEmptyString) {
    SendReqMessage original(1, 0, 0, ChatMessage("", 0, 1));
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<SendReqMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->uuid(), 1u);
    EXPECT_EQ(casted->msg().message(), "");
}

// Client messages
TEST(MessageRoundTrip, ClientConnectionRequestMessage) {
    ClientConnectionRequestMessage original;
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<ClientConnectionRequestMessage*>(result.get());
    EXPECT_NE(casted, nullptr) << "Should deserialize as ClientConnectionRequestMessage";
}

TEST(MessageRoundTrip, ClientKeepAliveMessage) {
    ClientKeepAliveMessage original(12345, 0, 98765);
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<ClientKeepAliveMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->client_uuid(), 12345u);
    EXPECT_EQ(casted->latest_index(), 98765u);
}

TEST(MessageRoundTrip, ClientSendRequestMessage) {
    ClientSendRequestMessage original(111, 222, "hello server");
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<ClientSendRequestMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->client_uuid(), 111u);
    EXPECT_EQ(casted->req_id(), 222u);
    EXPECT_EQ(casted->msg(), "hello server");
}

TEST(MessageRoundTrip, ClientDisconnectionRequestMessage) {
    ClientDisconnectionRequestMessage original(999);
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<ClientDisconnectionRequestMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->client_uuid(), 999u);
}

}