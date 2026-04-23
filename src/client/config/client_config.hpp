#ifndef CLIENT_CONFIG_H
#define CLIENT_CONFIG_H

#include <chrono>

namespace chat::client {

class ClientConfig {
public:
    static const ClientConfig& get();

    std::chrono::milliseconds keepalive_interval() const { return keepalive_interval_; }
    std::chrono::milliseconds retry_interval()     const { return retry_interval_; }
    std::chrono::milliseconds broker_timeout()     const { return broker_timeout_; }

private:
    ClientConfig();

    std::chrono::milliseconds keepalive_interval_;
    std::chrono::milliseconds retry_interval_;
    std::chrono::milliseconds broker_timeout_;
};

} // namespace chat::client

#endif // CLIENT_CONFIG_H
