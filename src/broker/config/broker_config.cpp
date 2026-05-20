#include "broker/config/broker_config.hpp"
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

    LogLevel::Level get_env_log_level(const char* name, LogLevel::Level default_val) {
        const char* val = std::getenv(name);
        if (val) {
            std::string s(val);
            s.erase(s.find_last_not_of(" \n\r\t\"'") + 1);
            s.erase(0, s.find_first_not_of(" \n\r\t\"'"));
            
            if (s == "DEBUG") return LogLevel::DEBUG;
            if (s == "INFO") return LogLevel::INFO;
            if (s == "WARN") return LogLevel::WARN;
            if (s == "ERROR") return LogLevel::ERROR;
            if (s == "FATAL") return LogLevel::FATAL;
        }
        return default_val;
    }
}

BrokerConfig::BrokerConfig() {
    log_level_ = get_env_log_level("LOG_LEVEL", LogLevel::INFO);
    min_brokers_ = get_env_int("MIN_BROKERS", 3);
    
    discovery_t_ = std::chrono::milliseconds(get_env_int("INIT_DISCOVERY_T_MS", 100));
    discovery_expire_min_ = std::chrono::milliseconds(get_env_int("INIT_DISCOVERY_EXPIRE_MIN_MS", 3000));
    discovery_expire_max_ = std::chrono::milliseconds(get_env_int("INIT_DISCOVERY_EXPIRE_MAX_MS", 5000));
    
    append_t_ = std::chrono::milliseconds(get_env_int("LEADER_APPEND_T_MS", 50));
    quiescent_discovery_t_ = std::chrono::milliseconds(get_env_int("LEADER_QUIESCENT_DISCOVERY_T_MS", 1000));
    worker_liveness_timeout_ = std::chrono::milliseconds(get_env_int("WORKER_LIVENESS_TIMEOUT_MS", 5000));
    
    election_timeout_min_ = std::chrono::milliseconds(get_env_int("ELECTION_TIMEOUT_MIN_MS", 2000));
    election_timeout_max_ = std::chrono::milliseconds(get_env_int("ELECTION_TIMEOUT_MAX_MS", 3700));
}

const BrokerConfig& BrokerConfig::get() {
    static BrokerConfig instance;
    return instance;
}

BrokerConfig& BrokerConfig::get_mut() {
    return const_cast<BrokerConfig&>(get());
}

}
