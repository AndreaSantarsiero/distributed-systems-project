#include <gtest/gtest.h>
#include "broker/network/network_map.hpp"

using namespace chat::broker;


// BrokerDescriptor tests
TEST(BrokerDescriptor, BasicConstruction) {
    BrokerDescriptor bd(42, "192.168.1.10", 8080);
    EXPECT_EQ(bd.uuid(), 42u);
    EXPECT_EQ(bd.address(), "192.168.1.10");
    EXPECT_EQ(bd.port(), 8080);
}


// BrokerMap tests
TEST(BrokerMap, AddAndFetch) {
    BrokerMap map;
    map.add(1, BrokerDescriptor(1, "10.0.0.1", 5000));
    map.add(2, BrokerDescriptor(2, "10.0.0.2", 5001));

    auto d1 = map.fetch(1);
    ASSERT_TRUE(d1.has_value());
    EXPECT_EQ(d1->uuid(), 1u);
    EXPECT_EQ(d1->address(), "10.0.0.1");
    EXPECT_EQ(d1->port(), 5000);

    auto d2 = map.fetch(2);
    ASSERT_TRUE(d2.has_value());
    EXPECT_EQ(d2->uuid(), 2u);
}

TEST(BrokerMap, FetchNonExistent) {
    BrokerMap map;
    auto result = map.fetch(999);
    EXPECT_FALSE(result.has_value());
}

TEST(BrokerMap, Remove) {
    BrokerMap map;
    map.add(1, BrokerDescriptor(1, "10.0.0.1", 5000));
    EXPECT_EQ(map.size(), 1u);

    map.remove(1);
    EXPECT_EQ(map.size(), 0u);
    EXPECT_FALSE(map.fetch(1).has_value());
}

TEST(BrokerMap, RemoveNonExistentIsNoop) {
    BrokerMap map;
    map.add(1, BrokerDescriptor(1, "10.0.0.1", 5000));
    map.remove(999); // should not crash
    EXPECT_EQ(map.size(), 1u);
}

TEST(BrokerMap, Clear) {
    BrokerMap map;
    map.add(1, BrokerDescriptor(1, "a", 1));
    map.add(2, BrokerDescriptor(2, "b", 2));
    map.add(3, BrokerDescriptor(3, "c", 3));
    EXPECT_EQ(map.size(), 3u);

    map.clear();
    EXPECT_EQ(map.size(), 0u);
}

TEST(BrokerMap, AddOverwritesExisting) {
    BrokerMap map;
    map.add(1, BrokerDescriptor(1, "old_addr", 1000));
    map.add(1, BrokerDescriptor(1, "new_addr", 2000));

    EXPECT_EQ(map.size(), 1u);
    auto d = map.fetch(1);
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->address(), "new_addr");
    EXPECT_EQ(d->port(), 2000);
}

TEST(BrokerMap, SizeTracking) {
    BrokerMap map;
    EXPECT_EQ(map.size(), 0u);
    map.add(1, BrokerDescriptor(1, "a", 1));
    EXPECT_EQ(map.size(), 1u);
    map.add(2, BrokerDescriptor(2, "b", 2));
    EXPECT_EQ(map.size(), 2u);
    map.remove(1);
    EXPECT_EQ(map.size(), 1u);
}

TEST(BrokerMap, EntriesIteration) {
    BrokerMap map;
    map.add(10, BrokerDescriptor(10, "x", 100));
    map.add(20, BrokerDescriptor(20, "y", 200));

    const auto& entries = map.entries();
    EXPECT_EQ(entries.size(), 2u);
    EXPECT_TRUE(entries.count(10) > 0);
    EXPECT_TRUE(entries.count(20) > 0);
}
