#include "broker/network/network_map.hpp"
#include <unordered_map>

namespace chat::broker {

BrokerMap::BrokerMap(std::unordered_map<uint64_t, NetDescriptor>&& map) 
: next_uuid_(0), map_(std::move(map)) {}

uint64_t BrokerMap::next_uuid() const { 
    return next_uuid_;
}

std::optional<NetDescriptor> BrokerMap::fetch(uint64_t uuid) const {
    auto iter = map_.find(uuid);
    if(iter != map_.end()) return iter->second;
    else return std::nullopt;
}

void BrokerMap::add(uint64_t uuid, const NetDescriptor& bd) {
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

const std::unordered_map<uint64_t, NetDescriptor>& BrokerMap::entries() const {
    return map_;
}

}