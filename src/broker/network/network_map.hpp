#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace chat::broker {

class BrokerDescriptor {
    public:
        BrokerDescriptor() = default;
        BrokerDescriptor(uint64_t uuid, std::string address, uint16_t port);
        uint64_t uuid() const;
        const std::string_view address() const;
        uint16_t port() const;
    private:
        uint64_t uuid_;
        std::string address_;
        uint16_t port_;
};

class BrokerMap {
    public:
        //New one is blank state.
        BrokerMap(std::unordered_map<std::string, BrokerDescriptor>&& map);
        //No copy constructor.
        BrokerMap(const BrokerMap &other) = delete;
        BrokerMap &operator=(BrokerMap& other) = delete;
        //Only moved.
        BrokerMap(BrokerMap &&) = default;
        BrokerMap &operator=(BrokerMap &&) = default;
        //Access.
        std::optional<BrokerDescriptor> fetch(const std::string& uuid) const;
        void add(const std::string& uuid, const BrokerDescriptor& bd);
        void remove(const std::string& uuid);
    private:
        std::unordered_map<std::string, BrokerDescriptor> map_;
};

}