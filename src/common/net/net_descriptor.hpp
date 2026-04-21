#ifndef UTILS_NET_DESCRIPTOR_H
#define UTILS_NET_DESCRIPTOR_H

#include <cstdint>
#include <string>

namespace chat {

class NetDescriptor {
    public:
        NetDescriptor() = default;
        NetDescriptor(uint64_t uuid, std::string address, uint16_t port);
        uint64_t uuid() const;
        const std::string& address() const;
        uint16_t port() const;
    private:
        uint64_t uuid_;
        std::string address_;
        uint16_t port_;
};

} //namespace chat

#endif //UTILS_NET_DESCRIPTOR_H