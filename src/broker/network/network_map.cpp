#include "broker/network/network_map.hpp"
#include <unordered_map>

namespace chat::broker {

BrokerDescriptor::BrokerDescriptor(uint64_t uuid, std::string address, uint16_t port)
: uuid_(uuid), address_(address), port_(port) {}

uint64_t BrokerDescriptor::uuid() const {
    return uuid_;
}

const std::string& BrokerDescriptor::address() const {
    return address_;
}

uint16_t BrokerDescriptor::port() const {
    return port_;
}

BrokerMap::BrokerMap(std::unordered_map<uint64_t, BrokerDescriptor>&& map) 
: next_uuid_(0), map_(std::move(map)) {}

uint64_t BrokerMap::next_uuid() const { 
    return next_uuid_;
}

std::optional<BrokerDescriptor> BrokerMap::fetch(uint64_t uuid) const {
    auto iter = map_.find(uuid);
    if(iter != map_.end()) return iter->second;
    else return std::nullopt;
}

void BrokerMap::add(uint64_t uuid, const BrokerDescriptor& bd) {
    map_.insert_or_assign(uuid, bd);
    if(next_uuid_ <= uuid) {
        next_uuid_ = uuid + 1;
    }
}

void BrokerMap::remove(uint64_t uuid) {
    auto iter = map_.find(uuid);
    if(iter == map_.end()) return;
    map_.erase(iter);
}

void BrokerMap::clear() {
    map_.clear();
}

std::size_t BrokerMap::size() const {
    return map_.size();
}

const std::unordered_map<uint64_t, BrokerDescriptor>& BrokerMap::entries() const {
    return map_;
}

}