#include <gtest/gtest.h>
#include "state/chat_state.hpp"
#include <cstdint>
#include <limits>

using namespace chat;


// EpochChat tests
TEST(EpochChat, AppendSequential) {
    EpochChat ec;
    EXPECT_EQ(ec.append(0, "msg0"), ChatStatus::OK);
    EXPECT_EQ(ec.append(1, "msg1"), ChatStatus::OK);
    EXPECT_EQ(ec.append(2, "msg2"), ChatStatus::OK);
}

TEST(EpochChat, AppendOutOfSequenceRejected) {
    EpochChat ec;
    EXPECT_EQ(ec.append(0, "msg0"), ChatStatus::OK);
    // Skipping index 1
    EXPECT_EQ(ec.append(2, "skip"), ChatStatus::OUT_OF_SEQUENCE);
}

TEST(EpochChat, AppendDuplicateRejected) {
    EpochChat ec;
    EXPECT_EQ(ec.append(0, "msg0"), ChatStatus::OK);
    // Same index again
    EXPECT_EQ(ec.append(0, "dup"), ChatStatus::OUT_OF_SEQUENCE);
}

TEST(EpochChat, GetIndex) {
    EpochChat ec;
    ec.append(0, "hello");
    ec.append(1, "world");

    auto r0 = ec.get_index(0);
    ASSERT_TRUE(r0.has_value());
    EXPECT_EQ(*r0, "hello");

    auto r1 = ec.get_index(1);
    ASSERT_TRUE(r1.has_value());
    EXPECT_EQ(*r1, "world");

    // Out of range
    auto r2 = ec.get_index(2);
    EXPECT_FALSE(r2.has_value());
}

TEST(EpochChat, GetAll) {
    EpochChat ec;
    ec.append(0, "a");
    ec.append(1, "b");
    ec.append(2, "c");

    auto all = ec.get_all();
    ASSERT_EQ(all.size(), 3u);
    EXPECT_EQ(all[0], "a");
    EXPECT_EQ(all[1], "b");
    EXPECT_EQ(all[2], "c");
}

TEST(EpochChat, LatestIndexAfterAppends) {
    EpochChat ec;
    ec.append(0, "a");
    EXPECT_EQ(ec.latest_index(), 0u);
    ec.append(1, "b");
    EXPECT_EQ(ec.latest_index(), 1u);
}

TEST(EpochChat, LatestIndexEmptyUnderflow) {
    // BUG: latest_index() returns next_-1 but next_ starts at 0
    // so this is uint64_t(0) - 1 = UINT64_MAX
    EpochChat ec;
    auto idx = ec.latest_index();
    // This test documents the current (buggy) behavior.
    // If the bug is fixed (e.g. returning 0 or std::optional), update this test.
    EXPECT_EQ(idx, std::numeric_limits<uint64_t>::max())
        << "Empty EpochChat::latest_index() underflows to UINT64_MAX";
}


// ChatState tests
TEST(ChatState, AppendAndRetrieve) {
    ChatState cs(0);
    EXPECT_EQ(cs.append_message(0, 0, "first"), ChatStatus::OK);
    EXPECT_EQ(cs.append_message(0, 1, "second"), ChatStatus::OK);

    auto msg = cs.get_index(0, 0);
    ASSERT_TRUE(msg.has_value());
    EXPECT_EQ(*msg, "first");

    msg = cs.get_index(0, 1);
    ASSERT_TRUE(msg.has_value());
    EXPECT_EQ(*msg, "second");
}

TEST(ChatState, AppendWrongEpochRejected) {
    ChatState cs(0);
    // Epoch 1 does not exist yet
    EXPECT_EQ(cs.append_message(1, 0, "bad"), ChatStatus::OUT_OF_SEQUENCE);
}

TEST(ChatState, CurrentEpoch) {
    ChatState cs(5);
    EXPECT_EQ(cs.current_epoch(), 5u);
}

TEST(ChatState, NewEpochAdvances) {
    ChatState cs(0);
    cs.new_epoch(1);
    EXPECT_EQ(cs.current_epoch(), 1u);

    // Can append to new epoch
    EXPECT_EQ(cs.append_message(1, 0, "msg"), ChatStatus::OK);
    // Can still append to old epoch
    EXPECT_EQ(cs.append_message(0, 0, "old"), ChatStatus::OK);
}

TEST(ChatState, NewEpochBackwardsThrows) {
    ChatState cs(5);
    EXPECT_THROW(cs.new_epoch(3), std::logic_error);
}

TEST(ChatState, NewEpochSameThrows) {
    ChatState cs(5);
    EXPECT_THROW(cs.new_epoch(5), std::logic_error);
}

TEST(ChatState, LatestIndexEmptyEpoch) {
    ChatState cs(0);
    // No messages appended — should this be 0 or underflow?
    auto idx = cs.latest_index(0);
    // Documents current behavior: delegates to EpochChat::latest_index()
    // which underflows when empty
    (void)idx; // We just ensure it doesn't crash
}

TEST(ChatState, GetAllSinceBasic) {
    ChatState cs(0);
    cs.append_message(0, 0, "a");
    cs.append_message(0, 1, "b");
    cs.append_message(0, 2, "c");

    auto entries = cs.get_all_since(0, 1);
    // Should return entries at index 1 and 2
    ASSERT_EQ(entries.size(), 2u);
    EXPECT_EQ(entries[0].index(), 1u);
    EXPECT_EQ(entries[0].msg(), "b");
    EXPECT_EQ(entries[1].index(), 2u);
    EXPECT_EQ(entries[1].msg(), "c");
}

TEST(ChatState, GetAllSinceAcrossEpochs) {
    ChatState cs(0);
    cs.append_message(0, 0, "e0m0");
    cs.append_message(0, 1, "e0m1");
    cs.new_epoch(1);
    cs.append_message(1, 0, "e1m0");
    cs.append_message(1, 1, "e1m1");

    auto entries = cs.get_all_since(0, 1);
    // Should return: e0m1, e1m0, e1m1
    ASSERT_EQ(entries.size(), 3u);
    EXPECT_EQ(entries[0].epoch(), 0u);
    EXPECT_EQ(entries[0].msg(), "e0m1");
    EXPECT_EQ(entries[1].epoch(), 1u);
    EXPECT_EQ(entries[1].msg(), "e1m0");
    EXPECT_EQ(entries[2].epoch(), 1u);
    EXPECT_EQ(entries[2].msg(), "e1m1");
}

TEST(ChatState, GetAllSinceOutOfRange) {
    ChatState cs(0);
    auto entries = cs.get_all_since(5, 0);
    EXPECT_TRUE(entries.empty());
}


// Entry tests
TEST(Entry, BasicAccessors) {
    Entry e(3, 7, "hello");
    EXPECT_EQ(e.epoch(), 3u);
    EXPECT_EQ(e.index(), 7u);
    EXPECT_EQ(e.msg(), "hello");
}

TEST(Entry, SerializedSizeConsistent) {
    Entry e(0, 0, "test");
    // epoch(8) + index(8) + len_prefix(2) + msg(4) = 22
    EXPECT_EQ(e.serialized_size(), sizeof(uint64_t)*2 + sizeof(uint16_t) + 4);
}
