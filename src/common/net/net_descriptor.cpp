#include "net_descriptor.hpp"

namespace chat {

NetDescriptor::NetDescriptor(uint64_t uuid, std::string address, uint16_t port)
: uuid_(uuid), address_(address), port_(port) {}

uint64_t NetDescriptor::uuid() const {
    return uuid_;
}

const std::string& NetDescriptor::address() const {
    return address_;
}

uint16_t NetDescriptor::port() const {
    return port_;
}

}

