#include "broker/protocol/message_handler.hpp"
#include "common/protocol/broker_message.hpp"

#include <stdexcept>

namespace chat::broker {

MessageHandler::MessageHandler() {}

void MessageHandler::on_sendreq(const SendReqMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'SendReqMessage'");
}

void MessageHandler::on_reqack(const RequestAckMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'RequestAckMessage'");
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

void MessageHandler::on_retransmitreq(const RetransmitRequestMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'RetransmitRequestMessage'");
}

void MessageHandler::on_retransmit(const RetransmitMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'RetransmitMessage'");
}

void MessageHandler::on_requestvote(const RequestVoteMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'RequestVoteMessage'");
}

void MessageHandler::on_voteack(const VoteAckMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'VoteAckMessage'");
}

void MessageHandler::on_discovery(const DiscoveryMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'DiscoveryMessage'");
}

void MessageHandler::on_map(const BrokerMapMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'BrokerMapMessage'");
}

void MessageHandler::on_mapack(const MapAckMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'MapAckMessage'");
}

void MessageHandler::on_leave(const BrokerLeaveMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'BrokerLeaveMessage'");
}

void MessageHandler::on_endquiescence(const EndQuiescenceMessage& msg){
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'EndQuiescenceMessage'");
}

void MessageHandler::on_clientconnreq(const ClientConnectionRequestMessage& msg) {
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'ClientConnectionRequestMessage'");
}

void MessageHandler::on_clientkeepalive(const ClientKeepAliveMessage& msg) {
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'ClientKeepAliveMessage'");
}

void MessageHandler::on_clientsendreq(const ClientSendRequestMessage& msg) {
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'ClientSendRequestMessage'");
}

void MessageHandler::on_clientdisconnect(const ClientDisconnectionRequestMessage& msg) {
    (void) msg;
    throw std::logic_error("Called unimplemented inherited broker message handler for 'ClientDisconnectionRequestMessage'");
}

} //namespace chat::broker