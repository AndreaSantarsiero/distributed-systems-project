#include <gtest/gtest.h>
#include "client/log/log_state.hpp"
#include <cstdint>
#include <optional>
#include <string>

namespace chat::client {

// ClientEntry Tests
TEST(ClientEntry, BasicAccessorsMsg) {
    ClientEntry e(3, 7, ChatMessage(std::string("hello"), 0, 1));
    EXPECT_EQ(e.epoch(), 3u);
    EXPECT_EQ(e.index(), 7u);
    EXPECT_EQ(e.type(), ClientEntry::Type::MSG);
    ASSERT_TRUE(e.data().has_value());
    EXPECT_EQ(e.data().value().message(), "hello");
    EXPECT_EQ(e.data().value().sender().first, 0);
    EXPECT_EQ(e.data().value().sender().second, 1);
}

TEST(ClientEntry, BasicAccessorsIgnore) {
    ClientEntry e(3, 7, std::nullopt);
    EXPECT_EQ(e.epoch(), 3u);
    EXPECT_EQ(e.index(), 7u);
    EXPECT_EQ(e.type(), ClientEntry::Type::IGNORE);
    EXPECT_FALSE(e.data().has_value());
}

TEST(ClientEntry, SerializedSizeConsistent) {
    ClientEntry e_msg(0, 0, ChatMessage(std::string("test"), 0, 1));
    // epoch(8) + index(8) + type(1) + len_prefix(2) + msg(4) = 23
    EXPECT_EQ(e_msg.serialized_size(), sizeof(uint64_t)*4 + sizeof(uint8_t) + sizeof(uint16_t) + 4);

    ClientEntry e_ign(0, 0, std::nullopt);
    // epoch(8) + index(8) + type(1) = 17
    EXPECT_EQ(e_ign.serialized_size(), sizeof(uint64_t)*2 + sizeof(uint8_t));
}

// ClientLogState Tests
TEST(ClientLogState, AppendSequential) {
    ClientLogState ec(0, 0);
    EXPECT_EQ(ec.append_message(ClientEntry(0, 1, ChatMessage(std::string("msg0"), 0, 1))), LogStatus::OK);
    EXPECT_EQ(ec.append_message(ClientEntry(0, 2, ChatMessage(std::string("msg1"), 0, 1))), LogStatus::OK);
    EXPECT_EQ(ec.append_message(ClientEntry(0, 3, ChatMessage(std::string("msg2"), 0, 1))), LogStatus::OK);
}

TEST(ClientLogState, AppendOutOfSequenceRejected) {
    ClientLogState ec(0, 0);
    EXPECT_EQ(ec.append_message(ClientEntry(0, 1, ChatMessage(std::string("msg0"), 0, 1))), LogStatus::OK);
    // Skipping index 2
    EXPECT_EQ(ec.append_message(ClientEntry(0, 3, ChatMessage(std::string("skip"), 0, 1))), LogStatus::OUT_OF_SEQUENCE);
}

TEST(ClientLogState, AppendDuplicateRejected) {
    ClientLogState ec(0, 0);
    EXPECT_EQ(ec.append_message(ClientEntry(0, 1, ChatMessage(std::string("msg0"), 0 ,1))), LogStatus::OK);
    // Same index again
    EXPECT_EQ(ec.append_message(ClientEntry(0, 1, ChatMessage(std::string("dup"), 0, 1))), LogStatus::OUT_OF_SEQUENCE);
}

TEST(ClientLogState, AppendWrongEpochRejected) {
    ClientLogState cs(0, 0);
    // Epoch 1 does not exist yet
    EXPECT_EQ(cs.append_message(ClientEntry(1, 0, ChatMessage(std::string("bad"), 0, 1))), LogStatus::OUT_OF_SEQUENCE);
}

TEST(ClientLogState, GetIndex) {
    ClientLogState ec(0, 0);
    ec.append_message(ClientEntry(0, 1, ChatMessage(std::string("hello"), 0 ,1)));
    ec.append_message(ClientEntry(0, 2, std::nullopt)); // Ignore message

    // Out of range
    auto r0 = ec.get_index(0);
    EXPECT_FALSE(r0.has_value());

    auto r1 = ec.get_index(1);
    ASSERT_TRUE(r1.has_value());
    EXPECT_EQ(r1->type(), ClientEntry::Type::MSG);
    EXPECT_EQ(r1->data().value().message(), "hello");

    auto r2 = ec.get_index(2);
    ASSERT_TRUE(r2.has_value());
    EXPECT_EQ(r2->type(), ClientEntry::Type::IGNORE);
    EXPECT_FALSE(r2->data().has_value());

    // Out of range
    auto r3 = ec.get_index(3);
    EXPECT_FALSE(r3.has_value());
}

TEST(ClientLogState, NewEpochAdvances) {
    ClientLogState cs(0, 0);
    cs.new_epoch(1);
    EXPECT_EQ(cs.current_epoch(), 1u);

    // Can append to new epoch
    EXPECT_EQ(cs.append_message(ClientEntry(1, 1, ChatMessage(std::string("msg"), 0, 1))), LogStatus::OK);
    // Cant append to old
    EXPECT_EQ(cs.append_message(ClientEntry(0, 2, ChatMessage(std::string("old"), 0, 1))), LogStatus::OUT_OF_SEQUENCE);
}

TEST(ClientLogState, NewEpochBackwardsThrows) {
    ClientLogState cs(5, 0);
    EXPECT_THROW(cs.new_epoch(3), std::logic_error);
}

TEST(ClientLogState, NewEpochSameThrows) {
    ClientLogState cs(5, 0);
    EXPECT_THROW(cs.new_epoch(5), std::logic_error);
}

TEST(ClientLogState, GetAllSinceAcrossEpochs) {
    ClientLogState cs(0, 0);
    cs.append_message(ClientEntry(0, 1, ChatMessage(std::string("e0m1"), 0, 1)));
    cs.new_epoch(1);
    cs.append_message(ClientEntry(1, 2, ChatMessage(std::string("e1m0"), 0, 1)));
    cs.append_message(ClientEntry(1, 3, ChatMessage(std::string("e1m1"), 0, 1)));

    auto entries = cs.get_all_since(1);
    // Should return: e0m1, e1m0, e1m1
    ASSERT_EQ(entries.size(), 3u);
    EXPECT_EQ(entries[0].epoch(), 0u);
    EXPECT_EQ(entries[0].data().value().message(), "e0m1");
    
    EXPECT_EQ(entries[1].epoch(), 1u);
    EXPECT_EQ(entries[1].data().value().message(), "e1m0");
    
    EXPECT_EQ(entries[2].epoch(), 1u);
    EXPECT_EQ(entries[2].data().value().message(), "e1m1");
}

TEST(ClientLogState, GetAllSinceOutOfRange) {
    ClientLogState cs(0, 0);
    auto entries = cs.get_all_since(1);
    EXPECT_TRUE(entries.empty());
}

TEST(ClientLogState, CommitMessage) {
    ClientLogState cs(0, 0);
    cs.append_message(ClientEntry(0, 1, ChatMessage(std::string("a"), 0, 1)));
    cs.append_message(ClientEntry(0, 2, ChatMessage(std::string("b"), 0, 1)));
    
    // Commit logic testing
    EXPECT_EQ(cs.latest_committed(), 0u);
    
    // Can only commit in strict sequential order
    EXPECT_EQ(cs.commit_message(2), LogStatus::OUT_OF_SEQUENCE);
    EXPECT_EQ(cs.latest_committed(), 0u);
    
    // Proper sequential commit
    EXPECT_EQ(cs.commit_message(1), LogStatus::OK);
    EXPECT_EQ(cs.latest_committed(), 1u);
    
    EXPECT_EQ(cs.commit_message(2), LogStatus::OK);
    EXPECT_EQ(cs.latest_committed(), 2u);
}

}