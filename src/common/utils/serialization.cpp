#include "common/utils/serialization.hpp"

SerializedIStream::SerializedIStream(std::span<uint8_t> area) 
: area_(area), index_(0) {}

SerializedOStream::SerializedOStream(std::span<uint8_t> area) 
: area_(area), index_(0) {}

std::size_t SerializedIStream::available() const {
    return area_.size() - index_;
}

std::size_t SerializedOStream::available() const {
     return area_.size() - index_;
}