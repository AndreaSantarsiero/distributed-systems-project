#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>

namespace chat::broker {

class BrokerDescriptor {
    public:
        BrokerDescriptor() = default;
        BrokerDescriptor(uint64_t uuid, std::string address, uint16_t port);
        uint64_t uuid() const;
        const std::string& address() const;
        uint16_t port() const;
    private:
        uint64_t uuid_;
        std::string address_;
        uint16_t port_;
};

class BrokerMap {
    public:
        BrokerMap() = default;
        BrokerMap(std::unordered_map<uint64_t, BrokerDescriptor>&& map);
        BrokerMap(const BrokerMap &other) = delete;
        BrokerMap &operator=(BrokerMap& other) = delete;
        BrokerMap(BrokerMap &&) = default;
        BrokerMap &operator=(BrokerMap &&) = default;
        uint64_t next_uuid() const;
        std::optional<BrokerDescriptor> fetch(uint64_t uuid) const;
        void add(uint64_t uuid, const BrokerDescriptor& bd);
        void remove(uint64_t uuid);
        void clear();
        std::size_t size() const;
        const std::unordered_map<uint64_t, BrokerDescriptor>& entries() const;
    private:
        uint64_t next_uuid_;
        std::unordered_map<uint64_t, BrokerDescriptor> map_;
};

} //namespace chat::broker