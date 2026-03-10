#include "message_handler.hpp"
#include "protocol/broker_message.hpp"
#include <stdexcept>

namespace chat::broker {

MessageHandler::MessageHandler() {}

void MessageHandler::on_requestvote(const RequestVoteMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'RequestVoteMessage'");
}

void MessageHandler::on_logappend(const LogAppendMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'LogAppendMessage'");
}

void MessageHandler::on_logack(const LogAckMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'LogAckMessage'");
}

void MessageHandler::on_logcommit(const LogCommitMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'LogCommitMessage'");
}

void MessageHandler::on_newmessage(const NewChatMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'NewChatMessage'");
}

}