#pragma once

#include "common/net/net_descriptor.hpp"

#include <cstdint>
#include <optional>
#include <unordered_map>

namespace chat::broker {

class BrokerMap {
    public:
        BrokerMap() = default;
        BrokerMap(std::unordered_map<uint64_t, NetDescriptor>&& map);
        BrokerMap(const BrokerMap &other) = delete;
        BrokerMap &operator=(BrokerMap& other) = delete;
        BrokerMap(BrokerMap &&) = default;
        BrokerMap &operator=(BrokerMap &&) = default;
        uint64_t next_uuid() const;
        std::optional<NetDescriptor> fetch(uint64_t uuid) const;
        void add(uint64_t uuid, const NetDescriptor& bd);
        void remove(uint64_t uuid);
        void clear();
        std::size_t size() const;
        const std::unordered_map<uint64_t, NetDescriptor>& entries() const;
    private:
        uint64_t next_uuid_;
        std::unordered_map<uint64_t, NetDescriptor> map_;
};

} //namespace chat::broker