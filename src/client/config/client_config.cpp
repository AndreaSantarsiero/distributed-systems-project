#include "client/config/client_config.hpp"
#include <cstdlib>

namespace chat::client {

namespace {
    int get_env_int(const char* name, int default_val) {
        const char* val = std::getenv(name);
        if (val) {
            try {
                return std::stoi(val);
            } catch (...) {}
        }
        return default_val;
    }
}

ClientConfig::ClientConfig() {
    keepalive_interval_ = std::chrono::milliseconds(get_env_int("CLIENT_KEEPALIVE_INTERVAL_MS", 100));
    retry_interval_     = std::chrono::milliseconds(get_env_int("CLIENT_RETRY_INTERVAL_MS",     500));
    broker_timeout_     = std::chrono::milliseconds(get_env_int("CLIENT_BROKER_TIMEOUT_MS",    1000));
}

const ClientConfig& ClientConfig::get() {
    static ClientConfig instance;
    return instance;
}

} // namespace chat::client
