#include "client/protocol/message_handler.hpp"

#include "common/protocol/client_message.hpp"

#include <stdexcept>

namespace chat::client {

MessageHandler::MessageHandler() {}

void MessageHandler::on_connectionack(const ConnectionAckMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited client message handler for 'ConnectionAckMessage'");
}

void MessageHandler::on_sendreqack(const SendRequestAckMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited client message handler for 'SendRequestAckMessage'");
}

void MessageHandler::on_commsince(const CommittedSinceMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited client message handler for 'CommittedSinceMessage'");
}

} //namespace chat::client