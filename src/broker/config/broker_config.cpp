#include "broker_config.hpp"
#include <cstdlib>
#include <string>

namespace chat::broker {

namespace {
    int get_env_int(const char* name, int default_val) {
        const char* val = std::getenv(name);
        if (val) {
            try {
                return std::stoi(val);
            } catch (...) {
                // Ignore parsing errors and return default
            }
        }
        return default_val;
    }
}

BrokerConfig::BrokerConfig() {
    min_brokers_ = get_env_int("MIN_BROKERS", 3);
    
    discovery_t_ = std::chrono::milliseconds(get_env_int("INIT_DISCOVERY_T_MS", 100));
    discovery_expire_min_ = std::chrono::milliseconds(get_env_int("INIT_DISCOVERY_EXPIRE_MIN_MS", 3000));
    discovery_expire_max_ = std::chrono::milliseconds(get_env_int("INIT_DISCOVERY_EXPIRE_MAX_MS", 5000));
    
    append_t_ = std::chrono::milliseconds(get_env_int("LEADER_APPEND_T_MS", 50));
    quiescent_discovery_t_ = std::chrono::milliseconds(get_env_int("LEADER_QUIESCENT_DISCOVERY_T_MS", 100));
    
    election_timeout_min_ = std::chrono::milliseconds(get_env_int("ELECTION_TIMEOUT_MIN_MS", 200));
    election_timeout_max_ = std::chrono::milliseconds(get_env_int("ELECTION_TIMEOUT_MAX_MS", 370));
}

const BrokerConfig& BrokerConfig::get() {
    static BrokerConfig instance;
    return instance;
}

}
