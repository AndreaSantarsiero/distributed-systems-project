#include "entry.hpp"

namespace chat::broker {

Entry::Entry(uint64_t epoch, uint64_t index, uint64_t sender, uint64_t req_id, EntryData data) 
: epoch_(epoch)
, index_(index)
, sender_(sender)
, req_id_(req_id)
, data_(data) {}

std::size_t Entry::serialized_size() const {
    std::size_t data_length = 0;
    switch(type()) {
    case Type::MSG:
        data_length = sizeof(uint64_t) + sizeof(uint64_t) + sizeof(uint16_t) + std::get<(uint8_t)Type::MSG>(data_).message().length();
        break;
    case Type::JOIN:
        data_length = sizeof(uint64_t) + sizeof(uint16_t) + std::get<(uint8_t)Type::JOIN>(data_).address().length() + sizeof(uint16_t);
        break;
    case Type::LEAVE:
        data_length = sizeof(uint64_t);
        break;
    }
    return sizeof(epoch_) + sizeof(index_) + sizeof(sender_) + sizeof(req_id_) + sizeof(uint8_t) + data_length;
}

uint64_t Entry::epoch() const {
    return epoch_;
}

uint64_t Entry::index() const {
    return index_;
}

uint64_t Entry::sender() const {
    return sender_;
}

uint64_t Entry::req_id() const {
    return req_id_;
}

Entry::Type Entry::type() const {
    return static_cast<Entry::Type>(data_.index());
}

EntryData Entry::data() const {
    return data_;
}

} //namespace chat::broker