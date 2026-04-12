#ifndef BROKER_CONFIG_H
#define BROKER_CONFIG_H

#include <chrono>
#include <cstddef>
#include "utils/logger.hpp"

namespace chat::broker {

class BrokerConfig {
public:
    static const BrokerConfig& get();

    LogLevel::Level log_level() const { return log_level_; }

    std::size_t min_brokers_for_operation() const { return min_brokers_; }
    std::chrono::milliseconds init_discovery_t() const { return discovery_t_; }
    std::chrono::milliseconds init_discovery_expire_min() const { return discovery_expire_min_; }
    std::chrono::milliseconds init_discovery_expire_max() const { return discovery_expire_max_; }
    
    std::chrono::milliseconds leader_append_t() const { return append_t_; }
    std::chrono::milliseconds leader_quiescent_discovery_t() const { return quiescent_discovery_t_; }
    std::chrono::milliseconds worker_liveness_timeout() const { return worker_liveness_timeout_; }
    
    std::chrono::milliseconds election_timeout_min() const { return election_timeout_min_; }
    std::chrono::milliseconds election_timeout_max() const { return election_timeout_max_; }

private:
    BrokerConfig();
    
    LogLevel::Level log_level_;
    std::size_t min_brokers_;
    std::chrono::milliseconds discovery_t_;
    std::chrono::milliseconds discovery_expire_min_;
    std::chrono::milliseconds discovery_expire_max_;
    
    std::chrono::milliseconds append_t_;
    std::chrono::milliseconds quiescent_discovery_t_;
    std::chrono::milliseconds worker_liveness_timeout_;
    
    std::chrono::milliseconds election_timeout_min_;
    std::chrono::milliseconds election_timeout_max_;
};

}

#endif // BROKER_CONFIG_H
