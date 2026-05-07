#include <gtest/gtest.h>

#include "common/log/entry.hpp"
#include "common/log/log_state.hpp"

#include <cstdint>

namespace chat::broker {

using LogState = LogState<Entry>;

// LogState tests
TEST(LogState, AppendSequential) {
    LogState ec(0,0);
    EXPECT_EQ(ec.append_message(Entry(0, 1, 0, 0, ChatMessage("msg0", 0 , 1))), LogStatus::OK);
    EXPECT_EQ(ec.append_message(Entry(0, 2, 0, 0, ChatMessage("msg1", 0 , 1))), LogStatus::OK);
    EXPECT_EQ(ec.append_message(Entry(0, 3, 0, 0, ChatMessage("msg2", 0 , 1))), LogStatus::OK);
}

TEST(LogState, AppendOutOfSequenceRejected) {
    LogState ec(0,0);
    EXPECT_EQ(ec.append_message(Entry(0, 1, 0, 0, ChatMessage("msg0", 0 , 1))), LogStatus::OK);
    // Skipping index 2
    EXPECT_EQ(ec.append_message(Entry(0, 3, 0, 0, ChatMessage("skip", 0 , 1))), LogStatus::OUT_OF_SEQUENCE);
}

TEST(LogState, AppendDuplicateRejected) {
    LogState ec(0,0);
    EXPECT_EQ(ec.append_message(Entry(0, 1, 0, 0, ChatMessage("msg0", 0 , 1))), LogStatus::OK);
    // Same index again
    EXPECT_EQ(ec.append_message(Entry(0, 1, 0, 0, ChatMessage("dup", 0 , 1))), LogStatus::OUT_OF_SEQUENCE);
}

TEST(LogState, GetIndex) {
    LogState ec(0, 0);
    ec.append_message(Entry(0, 1, 0, 0, ChatMessage("hello", 0 , 1)));
    ec.append_message(Entry(0, 2, 0, 0, ChatMessage("world", 0 , 1)));

    // Out of range
    auto r0 = ec.get_index(0);
    EXPECT_FALSE(r0.has_value());

    auto r1 = ec.get_index(1);
    ASSERT_TRUE(r1.has_value());
    auto data1 = std::get<(uint8_t)Entry::Type::MSG>(r1->data()); 
    EXPECT_EQ(data1.message(), "hello");

    auto r2 = ec.get_index(2);
    ASSERT_TRUE(r2.has_value());
    auto data2 = std::get<(uint8_t)Entry::Type::MSG>(r2->data()); 
    EXPECT_EQ(data2.message(), "world");

    // Out of range
    auto r3 = ec.get_index(3);
    EXPECT_FALSE(r3.has_value());
}

TEST(LogState, GetAll) {
    LogState ec(0,0);
    ec.append_message(Entry(0, 1, 0, 0, ChatMessage("a", 0 , 1)));
    ec.append_message(Entry(0, 2, 0, 0, ChatMessage("b", 0 , 1)));
    ec.append_message(Entry(0, 3, 0, 0, ChatMessage("c", 0 , 1)));

    auto all = ec.get_all_since(1);
    ASSERT_EQ(all.size(), 3u);
    auto res = std::array{"a", "b", "c"};
    for(int i = 0; i < 3; i++) {
        auto data = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(all[i].data());
        EXPECT_EQ(data.message(), res[i]);
    }
}

TEST(LogState, LatestIndexAfterAppends) {
    LogState ec(0,0);
    ec.append_message(Entry(0, 0, 0, 0, ChatMessage("a", 0 , 1)));
    EXPECT_EQ(ec.latest_log_index(), 0u);
    ec.append_message(Entry(0, 1, 0, 0, ChatMessage("b", 0, 1)));
    EXPECT_EQ(ec.latest_log_index(), 1u);
}

// LogState tests
TEST(LogState, AppendAndRetrieve) {
    LogState cs(0, 0);
    EXPECT_EQ(cs.append_message(Entry(0, 1, 0, 0, ChatMessage("first", 0 , 1))), LogStatus::OK);
    EXPECT_EQ(cs.append_message(Entry(0, 2, 0, 0, ChatMessage("second", 0 , 1))), LogStatus::OK);

    auto msg = cs.get_index(1);
    ASSERT_TRUE(msg.has_value());
    auto data1 = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(msg.value().data());
    EXPECT_EQ(data1.message(), "first");

    msg = cs.get_index(2);
    ASSERT_TRUE(msg.has_value());
    auto data2 = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(msg.value().data());
    EXPECT_EQ(data2.message(), "second");
}

TEST(LogState, AppendWrongEpochRejected) {
    LogState cs(0, 0);
    // Epoch 1 does not exist yet
    EXPECT_EQ(cs.append_message(Entry(1, 0, 0, 0, ChatMessage("bad", 0, 1))), LogStatus::OUT_OF_SEQUENCE);
}

TEST(LogState, CurrentEpoch) {
    LogState cs(5, 0);
    EXPECT_EQ(cs.current_epoch(), 5u);
}

TEST(LogState, NewEpochAdvances) {
    LogState cs(0, 0);
    cs.new_epoch(1);
    EXPECT_EQ(cs.current_epoch(), 1u);

    // Can append to new epoch
    EXPECT_EQ(cs.append_message(Entry(1, 1, 0, 0, ChatMessage("msg", 0, 1))), LogStatus::OK);
    // Cant append to old
    EXPECT_EQ(cs.append_message(Entry(0, 2, 1, 1, ChatMessage("old", 0 , 1))), LogStatus::OUT_OF_SEQUENCE);
}

TEST(LogState, NewEpochBackwardsThrows) {
    LogState cs(5, 0);
    EXPECT_THROW(cs.new_epoch(3), std::logic_error);
}

TEST(LogState, NewEpochSameThrows) {
    LogState cs(5, 0);
    EXPECT_THROW(cs.new_epoch(5), std::logic_error);
}

TEST(LogState, GetAllSinceBasic) {
    LogState cs(0, 0);
    EXPECT_EQ(cs.append_message(Entry(0, 1, 0, 0, ChatMessage("a", 0 , 1))), LogStatus::OK);
    EXPECT_EQ(cs.append_message(Entry(0, 2, 0, 0, ChatMessage("b", 0 , 1))), LogStatus::OK);
    EXPECT_EQ(cs.append_message(Entry(0, 3, 0, 0, ChatMessage("c", 0 , 1))), LogStatus::OK);

    auto entries = cs.get_all_since(2);
    // Should return entries at index 1 and 2
    ASSERT_EQ(entries.size(), 2u);
    EXPECT_EQ(entries[0].index(), 2u);
    auto data0 = std::get<(uint8_t)Entry::Type::MSG>(entries[0].data()); 
    EXPECT_EQ(data0.message(), "b");
    EXPECT_EQ(entries[1].index(), 3u);
    auto data1 = std::get<(uint8_t)Entry::Type::MSG>(entries[1].data()); 
    EXPECT_EQ(data1.message(), "c");
}

TEST(LogState, GetAllSinceAcrossEpochs) {
    LogState cs(0, 0);
    cs.append_message(Entry(0, 1, 0, 0, ChatMessage("e0m1", 0 , 1)));
    cs.new_epoch(1);
    cs.append_message(Entry(1, 2, 0, 0, ChatMessage("e1m0", 0 , 1)));
    cs.append_message(Entry(1, 3, 0, 0, ChatMessage("e1m1", 0 , 1)));

    auto entries = cs.get_all_since(1);
    // Should return: e0m1, e1m0, e1m1
    ASSERT_EQ(entries.size(), 3u);
    EXPECT_EQ(entries[0].epoch(), 0u);
    auto data0 = std::get<(uint8_t)Entry::Type::MSG>(entries[0].data()); 
    EXPECT_EQ(data0.message(), "e0m1");
    EXPECT_EQ(entries[1].epoch(), 1u);
    auto data1 = std::get<(uint8_t)Entry::Type::MSG>(entries[1].data()); 
    EXPECT_EQ(data1.message(), "e1m0");
    EXPECT_EQ(entries[2].epoch(), 1u);
    auto data2 = std::get<(uint8_t)Entry::Type::MSG>(entries[2].data()); 
    EXPECT_EQ(data2.message(), "e1m1");
}

TEST(LogState, GetAllSinceOutOfRange) {
    LogState cs(0, 0);
    auto entries = cs.get_all_since(1);
    EXPECT_TRUE(entries.empty());
}


// Entry tests
TEST(Entry, BasicAccessors) {
    Entry e(3, 7, 0, UINT64_MAX, ChatMessage("hello", 0, 1));
    auto data = std::get<(uint8_t)Entry::Type::MSG>(e.data()); 
    EXPECT_EQ(e.epoch(), 3u);
    EXPECT_EQ(e.index(), 7u);
    EXPECT_EQ(e.sender(), 0u);
    EXPECT_EQ(e.req_id(), UINT64_MAX);
    EXPECT_EQ(data.message(), "hello");
}

TEST(Entry, SerializedSizeConsistent) {
    Entry e(0, 0, 0, 0, ChatMessage("test", 0 , 1));
    // epoch(8) + index(8) + sender(8) + req(8) + id(1) + len_prefix(2) + msg(4) = 38
    EXPECT_EQ(e.serialized_size(), sizeof(uint64_t)*6 + sizeof(uint8_t) + sizeof(uint16_t) + 4);
}

}