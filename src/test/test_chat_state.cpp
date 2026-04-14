#include <gtest/gtest.h>
#include "log/log_state.hpp"
#include <cstdint>
#include <limits>

using namespace chat::broker;


// EpochLog tests
TEST(EpochLog, AppendSequential) {
    EpochLog ec;
    EXPECT_EQ(ec.append(0, "msg0"), LogStatus::OK);
    EXPECT_EQ(ec.append(1, "msg1"), LogStatus::OK);
    EXPECT_EQ(ec.append(2, "msg2"), LogStatus::OK);
}

TEST(EpochLog, AppendOutOfSequenceRejected) {
    EpochLog ec;
    EXPECT_EQ(ec.append(0, "msg0"), LogStatus::OK);
    // Skipping index 1
    EXPECT_EQ(ec.append(2, "skip"), LogStatus::OUT_OF_SEQUENCE);
}

TEST(EpochLog, AppendDuplicateRejected) {
    EpochLog ec;
    EXPECT_EQ(ec.append(0, "msg0"), LogStatus::OK);
    // Same index again
    EXPECT_EQ(ec.append(0, "dup"), LogStatus::OUT_OF_SEQUENCE);
}

TEST(EpochLog, GetIndex) {
    EpochLog ec;
    ec.append(0, "hello");
    ec.append(1, "world");

    auto r0 = ec.get_index(0);
    ASSERT_TRUE(r0.has_value());
    auto data0 = std::get<(uint8_t)Entry::Type::MSG>(*r0); 
    EXPECT_EQ(data0, "hello");

    auto r1 = ec.get_index(1);
    ASSERT_TRUE(r1.has_value());
    auto data1 = std::get<(uint8_t)Entry::Type::MSG>(*r1); 
    EXPECT_EQ(data1, "world");

    // Out of range
    auto r2 = ec.get_index(2);
    EXPECT_FALSE(r2.has_value());
}

TEST(EpochLog, GetAll) {
    EpochLog ec;
    ec.append(0, "a");
    ec.append(1, "b");
    ec.append(2, "c");

    auto all = ec.get_all();
    ASSERT_EQ(all.size(), 3u);
    auto res = std::array{"a", "b", "c"};
    for(int i = 0; i < 3; i++) {
        auto data = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(all[i]);
        EXPECT_EQ(data, res[i]);
    }
}

TEST(EpochLog, LatestIndexAfterAppends) {
    EpochLog ec;
    ec.append(0, "a");
    EXPECT_EQ(ec.latest_index(), 0u);
    ec.append(1, "b");
    EXPECT_EQ(ec.latest_index(), 1u);
}

TEST(EpochLog, LatestIndexEmptyUnderflow) {
    EpochLog ec;
    auto idx = ec.latest_index();
    EXPECT_EQ(idx, std::numeric_limits<uint64_t>::max())
        << "Empty EpochLog::latest_index() underflows to UINT64_MAX";
}


// LogState tests
TEST(LogState, AppendAndRetrieve) {
    LogState cs(0);
    EXPECT_EQ(cs.append_message(Entry(0, 0, "first")), LogStatus::OK);
    EXPECT_EQ(cs.append_message(Entry(0, 1, "second")), LogStatus::OK);

    auto msg = cs.get_index(0, 0);
    ASSERT_TRUE(msg.has_value());
    auto data1 = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(msg.value());
    EXPECT_EQ(data1, "first");

    msg = cs.get_index(0, 1);
    ASSERT_TRUE(msg.has_value());
    auto data2 = std::get<static_cast<uint8_t>(Entry::Type::MSG)>(msg.value());
    EXPECT_EQ(data2, "second");
}

TEST(LogState, AppendWrongEpochRejected) {
    LogState cs(0);
    // Epoch 1 does not exist yet
    EXPECT_EQ(cs.append_message(Entry(1, 0, "bad")), LogStatus::OUT_OF_SEQUENCE);
}

TEST(LogState, CurrentEpoch) {
    LogState cs(5);
    EXPECT_EQ(cs.current_epoch(), 5u);
}

TEST(LogState, NewEpochAdvances) {
    LogState cs(0);
    cs.new_epoch(1);
    EXPECT_EQ(cs.current_epoch(), 1u);

    // Can append to new epoch
    EXPECT_EQ(cs.append_message(Entry(1, 0, "msg")), LogStatus::OK);
    // Can still append to old epoch
    EXPECT_EQ(cs.append_message(Entry(0, 0, "old")), LogStatus::OK);
}

TEST(LogState, NewEpochBackwardsThrows) {
    LogState cs(5);
    EXPECT_THROW(cs.new_epoch(3), std::logic_error);
}

TEST(LogState, NewEpochSameThrows) {
    LogState cs(5);
    EXPECT_THROW(cs.new_epoch(5), std::logic_error);
}

TEST(LogState, LatestIndexEmptyEpoch) {
    LogState cs(0);
    auto idx = cs.latest_index(0);
    (void)idx;
}

TEST(LogState, GetAllSinceBasic) {
    LogState cs(0);
    cs.append_message(Entry(0, 0, "a"));
    cs.append_message(Entry(0, 1, "b"));
    cs.append_message(Entry(0, 2, "c"));

    auto entries = cs.get_all_since(0, 1);
    // Should return entries at index 1 and 2
    ASSERT_EQ(entries.size(), 2u);
    EXPECT_EQ(entries[0].index(), 1u);
    auto data0 = std::get<(uint8_t)Entry::Type::MSG>(entries[0].data()); 
    EXPECT_EQ(data0, "b");
    EXPECT_EQ(entries[1].index(), 2u);
    auto data1 = std::get<(uint8_t)Entry::Type::MSG>(entries[1].data()); 
    EXPECT_EQ(data1, "c");
}

TEST(LogState, GetAllSinceAcrossEpochs) {
    LogState cs(0);
    cs.append_message(Entry(0, 0, "e0m0"));
    cs.append_message(Entry(0, 1, "e0m1"));
    cs.new_epoch(1);
    cs.append_message(Entry(1, 0, "e1m0"));
    cs.append_message(Entry(1, 1, "e1m1"));

    auto entries = cs.get_all_since(0, 1);
    // Should return: e0m1, e1m0, e1m1
    ASSERT_EQ(entries.size(), 3u);
    EXPECT_EQ(entries[0].epoch(), 0u);
    auto data0 = std::get<(uint8_t)Entry::Type::MSG>(entries[0].data()); 
    EXPECT_EQ(data0, "e0m1");
    EXPECT_EQ(entries[1].epoch(), 1u);
    auto data1 = std::get<(uint8_t)Entry::Type::MSG>(entries[1].data()); 
    EXPECT_EQ(data1, "e1m0");
    EXPECT_EQ(entries[2].epoch(), 1u);
    auto data2 = std::get<(uint8_t)Entry::Type::MSG>(entries[2].data()); 
    EXPECT_EQ(data2, "e1m1");
}

TEST(LogState, GetAllSinceOutOfRange) {
    LogState cs(0);
    auto entries = cs.get_all_since(5, 0);
    EXPECT_TRUE(entries.empty());
}


// Entry tests
TEST(Entry, BasicAccessors) {
    Entry e(3, 7, "hello");
    auto data = std::get<(uint8_t)Entry::Type::MSG>(e.data()); 
    EXPECT_EQ(e.epoch(), 3u);
    EXPECT_EQ(e.index(), 7u);
    EXPECT_EQ(data, "hello");
}

TEST(Entry, SerializedSizeConsistent) {
    Entry e(0, 0, "test");
    // epoch(8) + index(8) + len_prefix(2) + msg(4) = 22
    EXPECT_EQ(e.serialized_size(), sizeof(uint64_t)*2 + sizeof(uint8_t) + sizeof(uint16_t) + 4);
}
