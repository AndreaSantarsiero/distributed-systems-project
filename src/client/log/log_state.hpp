#ifndef CLIENT_LOG_STATE_H
#define CLIENT_LOG_STATE_H

#include "common/log/client_entry.hpp"
#include "common/log/log_state.hpp"

namespace chat::client {

using ClientLogState = LogState<ClientEntry>;

} //namespace chat::client

#endif //CLIENT_LOG_STATE_H