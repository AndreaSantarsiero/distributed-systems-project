#include <gtest/gtest.h>
#include "broker/log/log_state.hpp"
#include <cstdint>
#include <string>

namespace chat::broker {

// Helper to extract string from Entry
std::string extract_msg(const Entry& e) {
    return std::get<static_cast<uint8_t>(Entry::Type::MSG)>(e.data()).message();
}

TEST(LogStateAdvanced, MultiEpochSimulation) {

    // 1. Setup phase

    // Initialize LogState (we expect the first message to be index 1)
    LogState log_state(0, 0);

    // EPOCH 0
    EXPECT_EQ(log_state.append_message(Entry(0, 1, 0, 0,  ChatMessage("m1_e0", 0, 1))), LogStatus::OK);
    EXPECT_EQ(log_state.append_message(Entry(0, 2, 0, 0,  ChatMessage("m2_e0", 0, 1))), LogStatus::OK);

    // Leader changes or cluster state changes -> EPOCH 1
    log_state.new_epoch(1);
    
    // EPOCH 1
    // The previous indices were 1, 2. The next one must be 3 to be sequential
    EXPECT_EQ(log_state.append_message(Entry(1, 3, 0, 0,  ChatMessage("m3_e1", 0, 1))), LogStatus::OK);
    EXPECT_EQ(log_state.append_message(Entry(1, 4, 0, 0,  ChatMessage("m4_e1", 0, 1))), LogStatus::OK);
    EXPECT_EQ(log_state.append_message(Entry(1, 5, 0, 0,  ChatMessage("m5_e1", 0, 1))), LogStatus::OK);

    // Leader changes again -> EPOCH 2
    log_state.new_epoch(2);

    // EPOCH 2
    EXPECT_EQ(log_state.append_message(Entry(2, 6, 0, 0, ChatMessage("m6_e2", 0, 1))), LogStatus::OK);

    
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

TEST(LogStateAdvanced, IllegalGetsAndBoundaries) {
    LogState log_state(0, 0);
    EXPECT_EQ(log_state.append_message(Entry(0, 1, 0, 0,  ChatMessage("A", 0, 1))), LogStatus::OK);
    
    // Illegal get: index 0 doesn't exist
    auto msg0 = log_state.get_index(0);
    EXPECT_FALSE(msg0.has_value()) << "Index 0 doesn't exist. Should not have a value.";
    
    // Illegal get: index 2 doesn't exist
    auto msg2 = log_state.get_index(2);
    EXPECT_FALSE(msg2.has_value()) << "Index 2 doesn't exist. Should not have a value.";
    
    auto future_all = log_state.get_all_since(10);
    EXPECT_TRUE(future_all.empty()) << "Get all since 10 should be empty since the latest index is 1.";
}

TEST(LogStateAdvanced, MultipleEpochSkips) {
    LogState log_state(0, 0);
    EXPECT_EQ(log_state.append_message(Entry(0, 1, 0, 0,  ChatMessage("m1_e0", 0, 1))), LogStatus::OK);
    
    // Skip epoch 1, directly to epoch 2
    log_state.new_epoch(2);
    EXPECT_EQ(log_state.append_message(Entry(2, 2, 0, 0,  ChatMessage("m2_e2", 0, 1))), LogStatus::OK);
    
    // Skip directly to epoch 5
    log_state.new_epoch(5);
    EXPECT_EQ(log_state.append_message(Entry(5, 3, 0, 0,  ChatMessage("m3_e5", 0, 1))), LogStatus::OK);
    
    auto data_all = log_state.get_all_since(1);
    ASSERT_EQ(data_all.size(), 3u) << "should have 3 messages: m1_e0, m2_e2, m3_e5";
    EXPECT_EQ(extract_msg(data_all[0]), "m1_e0");
    EXPECT_EQ(extract_msg(data_all[1]), "m2_e2");
    EXPECT_EQ(extract_msg(data_all[2]), "m3_e5");
    
    // Test that we can still get specific indices correctly even with epoch skips
    auto msg3 = log_state.get_index(3);
    EXPECT_TRUE(msg3.has_value()) << "Index 3 should be present";
    if (msg3.has_value()) {
        EXPECT_EQ(extract_msg(msg3.value()), "m3_e5");
    }
}

TEST(LogStateAdvanced, BackwardsEpochSecurity) {
    LogState log_state(0, 0);
    log_state.new_epoch(5);
    
    // Trying to set an epoch that is lower or equal to the current one should throw an exception
    EXPECT_THROW(log_state.new_epoch(3), std::logic_error) << "Should not allow setting epoch to a lower value than current";
    EXPECT_THROW(log_state.new_epoch(5), std::logic_error) << "Should not allow setting epoch to the same value as current";
}

}