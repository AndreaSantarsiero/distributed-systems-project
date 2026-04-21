#ifndef CHAT_STATE_H
#define CHAT_STATE_H

#include "common/log/entry.hpp"
#include "common/log/log_state.hpp"

namespace chat::broker {

using LogState = LogState<Entry>;

} //namespace chat::broker

#endif