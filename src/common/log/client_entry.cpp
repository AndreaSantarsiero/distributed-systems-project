#include "client_entry.hpp"

namespace chat::client {

ClientEntry::ClientEntry(uint64_t epoch, uint64_t index, ClientEntryData data) 
: epoch_(epoch), index_(index), data_(data) {}

std::size_t ClientEntry::serialized_size() const {
    std::size_t data_length = 0;
    switch(type()) {
    case Type::MSG:
        data_length = sizeof(uint64_t) + sizeof(uint64_t) + sizeof(uint16_t) + data_.value().message().length();
        break;
    case Type::IGNORE:
        data_length = 0;
        break;
    }
    return sizeof(epoch_) + sizeof(index_) + sizeof(uint8_t) + data_length;
}

uint64_t ClientEntry::epoch() const {
    return epoch_;
}

uint64_t ClientEntry::index() const {
    return index_;
}

ClientEntry::Type ClientEntry::type() const {
    if(data_.has_value()) return ClientEntry::Type::MSG;
    else return ClientEntry::Type::IGNORE;
}

ClientEntryData ClientEntry::data() const {
    return data_;
}

} //namespace chat::client