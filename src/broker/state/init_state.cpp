#include "init_state.hpp"
#include <boost/asio/error.hpp>
#include <boost/asio/io_context.hpp>

#include "broker.hpp"

namespace chat::broker{

InitBrokerState::InitBrokerState(Broker& broker)
: BrokerState(broker), timeout_timer_(broker.context()){
    timer_reset();
}

void InitBrokerState::on_requestvote(const RequestVoteMessage& msg) {
    (void) msg;
    //TODO construct worker state and call broker.transition(new state);
}

void InitBrokerState::on_logappend(const LogAppendMessage& msg) {
    (void) msg;
    //TODO construct worker state and call broker.transition(new state);
}

void InitBrokerState::on_logack(const LogAckMessage& msg) {
    (void) msg;
    //TODO construct worker state and call broker.transition(new state);
}

void InitBrokerState::on_logcommit(const LogCommitMessage& msg) {
    (void) msg;
    //TODO construct worker state and call broker.transition(new state);
}

void InitBrokerState::on_newmessage(const NewChatMessage& msg) {
    (void) msg;
    //TODO construct worker state and call broker.transition(new state);
}

void InitBrokerState::timer_reset(){
    timeout_timer_.expires_from_now(boost::posix_time::seconds(5));
    timeout_timer_.async_wait([this](boost::system::error_code ec){
        if(ec == boost::asio::error::operation_aborted) return;
        be_leader();
    });
}

void InitBrokerState::be_leader(){
    //TODO construct leader state and call broker.transition(new state);
}

}
chat::broker::InitBrokerState::~InitBrokerState() = default;
