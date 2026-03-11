#include "serialization.hpp"

SerializedIStream::SerializedIStream(uint8_t* buffer, std::size_t len) 
: area_(buffer, len), index_(0) {}

SerializedOStream::SerializedOStream(uint8_t* buffer, std::size_t len) 
: area_(buffer, len), index_(0) {}

std::size_t SerializedIStream::available() const {
    return area_.size() - index_;
}

std::size_t SerializedOStream::available() const {
     return area_.size() - index_;
}