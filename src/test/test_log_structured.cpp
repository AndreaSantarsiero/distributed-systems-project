#include <gtest/gtest.h>
#include "log/log_state.hpp"
#include <cstdint>
#include <string>

using namespace chat::broker;

// Helper to extract string from Entry
std::string extract_msg(const Entry& e) {
    return std::get<static_cast<uint8_t>(Entry::Type::MSG)>(e.data());
}

TEST(LogStateAdvanced, MultiEpochSimulation) {

    // 1. Setup phase

    // Initialize LogState (we expect the first message to be index 1)
    LogState log_state(0, 0);

    // EPOCH 0
    EXPECT_EQ(log_state.append_message(Entry(0, 1, "m1_e0")), LogStatus::OK);
    EXPECT_EQ(log_state.append_message(Entry(0, 2, "m2_e0")), LogStatus::OK);

    // Leader changes or cluster state changes -> EPOCH 1
    log_state.new_epoch(1);
    
    // EPOCH 1
    // The previous indices were 1, 2. The next one must be 3 to be sequential
    EXPECT_EQ(log_state.append_message(Entry(1, 3, "m3_e1")), LogStatus::OK);
    EXPECT_EQ(log_state.append_message(Entry(1, 4, "m4_e1")), LogStatus::OK);
    EXPECT_EQ(log_state.append_message(Entry(1, 5, "m5_e1")), LogStatus::OK);

    // Leader changes again -> EPOCH 2
    log_state.new_epoch(2);

    // EPOCH 2
    EXPECT_EQ(log_state.append_message(Entry(2, 6, "m6_e2")), LogStatus::OK);

    
    // 2. Test phase

    // A broker requests a specific past message from Epoch 0 (Index 2)
    auto msg2 = log_state.get_index(2);
    ASSERT_TRUE(msg2.has_value()) << "Failed to retrieve index 2 from Epoch 0";
    EXPECT_EQ(extract_msg(msg2.value()), "m2_e0") << "Error: expected m2_e0, got " << extract_msg(msg2.value());

    // A broker requests a specific message from Epoch 1 (Index 3)
    auto msg3 = log_state.get_index(3);
    ASSERT_TRUE(msg3.has_value()) << "Failed to retrieve index 3 from Epoch 1";
    EXPECT_EQ(extract_msg(msg3.value()), "m3_e1") << "Error: expected m3_e1, got " << extract_msg(msg3.value());

    // A broker requests another specific message from Epoch 1 (Index 5)
    auto msg5 = log_state.get_index(5);
    ASSERT_TRUE(msg5.has_value()) << "Failed to retrieve index 5 from Epoch 1";
    EXPECT_EQ(extract_msg(msg5.value()), "m5_e1") << "Error: expected m5_e1, got " << extract_msg(msg5.value());

    // A broker needs to pull all data starting from Index 4 (Epoch 1 and 2)
    auto pull_data = log_state.get_all_since(4);
    ASSERT_EQ(pull_data.size(), 3u) << "Expected 3 messages: m4_e1, m5_e1, m6_e2";
    EXPECT_EQ(extract_msg(pull_data[0]), "m4_e1") << "Error: expected m4_e1, got " << extract_msg(pull_data[0]);
    EXPECT_EQ(extract_msg(pull_data[1]), "m5_e1") << "Error: expected m5_e1, got " << extract_msg(pull_data[1]);
    EXPECT_EQ(extract_msg(pull_data[2]), "m6_e2") << "Error: expected m6_e2, got " << extract_msg(pull_data[2]);
}
