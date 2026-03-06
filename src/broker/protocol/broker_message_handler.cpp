#include "broker_message_handler.hpp"
#include "protocol/broker_message.hpp"
#include <stdexcept>

namespace chat::broker::msg {

BrokerMessageHandler::BrokerMessageHandler() {}

void BrokerMessageHandler::on_requestvote(const RequestVoteMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'RequestVoteMessage'");
}

void BrokerMessageHandler::on_logappend(const LogAppendMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'LogAppendMessage'");
}

void BrokerMessageHandler::on_logack(const LogAckMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'LogAckMessage'");
}

void BrokerMessageHandler::on_logcommit(const LogCommitMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'LogCommitMessage'");
}

void BrokerMessageHandler::on_newmessage(const NewChatMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'NewChatMessage'");
}

}