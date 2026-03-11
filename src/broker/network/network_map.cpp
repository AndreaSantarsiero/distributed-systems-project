#include "network_map.hpp"
#include <string>
#include <string_view>
#include <unordered_map>

namespace chat::broker {

BrokerDescriptor::BrokerDescriptor(std::string uuid, std::string address, uint16_t port)
: uuid_(uuid), address_(address), port_(port) {}

const std::string_view BrokerDescriptor::uuid() const {
    return uuid_;
}

const std::string_view BrokerDescriptor::address() const {
    return address_;
}

uint16_t BrokerDescriptor::port() const {
    return port_;
}

BrokerMap::BrokerMap(std::unordered_map<std::string, BrokerDescriptor>&& map) 
: map_(map) {}

std::optional<BrokerDescriptor> BrokerMap::fetch(const std::string& uuid) const {
    auto iter = map_.find(uuid);
    if(iter != map_.end()) return BrokerDescriptor(iter->second);
    else return std::nullopt;
}

void BrokerMap::add(const std::string& uuid, const BrokerDescriptor& bd) {
    // Use insert_or_assign so we don't require BrokerDescriptor to be default-constructible.
    map_.insert_or_assign(uuid, bd);
}

void BrokerMap::remove(const std::string& uuid) {
    auto iter = map_.find(uuid);
    if(iter == map_.end()) return;
    map_.erase(iter);
}

}