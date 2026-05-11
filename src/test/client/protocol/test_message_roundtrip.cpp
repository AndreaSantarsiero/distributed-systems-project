#include <gtest/gtest.h>
#include "common/protocol/client_message.hpp"
#include "client/protocol/client_deserializer.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace chat::client {

static std::unique_ptr<ClientMessage> round_trip(const ClientMessage& msg) {
    std::vector<uint8_t> buf(4096, 0);
    auto written = msg.serialize(buf);
    EXPECT_GT(written, 0u);
    
    auto span = std::span<uint8_t>(buf.data(), written);
    MessageDeserializer des(span);
    EXPECT_TRUE(des.valid());
    return des.get_message();
}

TEST(ClientMessageRoundTrip, ConnectionAckMessage) {
    ConnectionAckMessage original(11, 12345, 98765);
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<ConnectionAckMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->broker(), 11u);
    EXPECT_EQ(casted->assigned_uuid(), 12345u);
    EXPECT_EQ(casted->committed_index(), 98765u);
}

TEST(ClientMessageRoundTrip, SendRequestAckMessage) {
    SendRequestAckMessage original(55555, true);
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<SendRequestAckMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->req_id(), 55555u);
    EXPECT_EQ(casted->result(), true);
}

TEST(ClientMessageRoundTrip, CommittedSinceMessageEmpty) {
    std::vector<ClientEntry> uncommitted;
    CommittedSinceMessage original(100, 10, std::move(uncommitted));
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<CommittedSinceMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    EXPECT_EQ(casted->latest_index(), 100u);
    EXPECT_EQ(casted->latest_acked(), 10u);
    EXPECT_TRUE(casted->uncommitted().empty());
}

TEST(ClientMessageRoundTrip, CommittedSinceMessageWithEntries) {
    std::vector<ClientEntry> uncommitted;
    uncommitted.emplace_back(1, 10, ChatMessage("First message", 0, 1));
    uncommitted.emplace_back(1, 11, ChatMessage("Second message", 0, 2));
    uncommitted.emplace_back(1, 12, std::nullopt); // Ignore entry

    CommittedSinceMessage original(200, 10, std::move(uncommitted));
    auto result = round_trip(original);
    ASSERT_NE(result, nullptr);
    auto* casted = dynamic_cast<CommittedSinceMessage*>(result.get());
    ASSERT_NE(casted, nullptr);
    
    EXPECT_EQ(casted->latest_index(), 200u);
    EXPECT_EQ(casted->latest_acked(), 10u);
    const auto& entries = casted->uncommitted();
    ASSERT_EQ(entries.size(), 3u);
    
    EXPECT_EQ(entries[0].epoch(), 1u);
    EXPECT_EQ(entries[0].index(), 10u);
    EXPECT_EQ(entries[0].type(), ClientEntry::Type::MSG);
    EXPECT_EQ(entries[0].data().value().message(), "First message");
    EXPECT_EQ(entries[0].data().value().sender().second, 1);

    EXPECT_EQ(entries[1].epoch(), 1u);
    EXPECT_EQ(entries[1].index(), 11u);
    EXPECT_EQ(entries[1].type(), ClientEntry::Type::MSG);
    EXPECT_EQ(entries[1].data().value().message(), "Second message");
    EXPECT_EQ(entries[1].data().value().sender().second, 2);

    EXPECT_EQ(entries[2].epoch(), 1u);
    EXPECT_EQ(entries[2].index(), 12u);
    EXPECT_EQ(entries[2].type(), ClientEntry::Type::IGNORE);
    EXPECT_FALSE(entries[2].data().has_value());
}

}