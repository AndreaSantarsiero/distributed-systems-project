#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <chrono>
#include <cstdint>
#include <array>
#include <boost/asio.hpp>



/**
 * @file network.hpp
 * @brief Network abstraction layer using Boost.Asio for TCP and UDP communication
 */
namespace net {

    // defining alias for human readability
    namespace asio = boost::asio;
    using tcp = asio::ip::tcp;
    using udp = asio::ip::udp;

    using error_code = boost::system::error_code;
    using Message = std::string;    // encoded JSON string

    using UdpSendHandler = std::function<void(error_code)>;    // callback "on_done"
    using UdpReceiveHandler = std::function<void(const Message &msg, const udp::endpoint &from)>;    // callback "on_msg"

    using TcpSendHandler   = std::function<void(error_code)>;    // callback "on_done"
    using TcpReceiveHandler= std::function<void(error_code, Message)>;    // callback "on_msg"
    using TcpHeaderHandler = std::function<void(error_code, std::size_t)>;    // callback "on_header"



    /**
     * @brief Represents a TCP session with asynchronous send/receive capabilities
     */
    class TcpSession : public std::enable_shared_from_this<TcpSession> {
        public:
            explicit TcpSession(tcp::socket socket);
            ~TcpSession();

            tcp::socket &socket() { return socket_; }
            tcp::endpoint remote_endpoint() const { return socket_.remote_endpoint(); }

            /**
             * @brief Asynchronously send a message over this TCP session
             * @param msg The message to send (encoded as a std::string)
             */
            void async_send(const Message &msg, TcpSendHandler on_done);

            /**
             * @brief Asynchronously receive a message from this TCP session
             * The message is expected to be prefixed with a 4-byte length header (network byte order)
             * @param on_msg Callback function to handle the received message or any errors
             */
            void async_receive(TcpReceiveHandler on_msg);

            /**
             * @brief Close the TCP session and its underlying socket
             */
            void close();


        private:
            tcp::socket socket_;
            std::vector<char> read_buffer_;

            /**
             * @brief Internal function to read the 4-byte length header of an incoming TCP message
             * @param on_header Callback function to handle the header read result (error code and message)
             */
            void do_read_header(TcpHeaderHandler on_header);

            /**
             * @brief Internal function to read the body of an incoming TCP message after the header has been read
             * @param length The length of the message body to read (as specified in the header)
             * @param on_msg Callback function to handle the received message or any errors
             */
            void do_read_body(std::size_t length, TcpReceiveHandler on_msg);
    };


    // defining alias for human readability
    using TcpSessionPtr = std::shared_ptr<TcpSession>;
    using TcpConnectHandler = std::function<void(error_code, TcpSessionPtr)>;    // callback "on_connect"
    using TcpAcceptHandler  = std::function<void(TcpSessionPtr)>;    // callback "on_accept"



    /**
     * @brief Configuration struct for Network class
     * Contains parameters for binding, broadcasting, and UDP receive timeout
     */
    struct Config {
        std::string bind_address = "0.0.0.0";
        uint16_t bind_port = 0;
        std::string broadcast_address = "255.255.255.255";
        uint16_t broadcast_port = 0;
        std::chrono::milliseconds udp_receive_timeout{0};
    };
    


    /**
     * @brief Network class providing TCP and UDP communication functionalities
     */
    class Network {
        public:
            explicit Network(asio::io_context &io, Config cfg);
            ~Network();

            // non-copyable, movable
            Network(const Network &) = delete;
            Network &operator=(const Network &) = delete;
            Network(Network &&) noexcept = default;
            Network &operator=(Network &&) noexcept = default;

            /**
             * @brief Set the handler for incoming UDP messages
             * @param on_msg Callback function to handle received messages
             */
            void set_receive_handler(UdpReceiveHandler on_msg) { receive_handler_ = std::move(on_msg); }

            /**
             * @brief Start the network services (UDP receive loop, etc..)
             * This function should be called after setting up handlers and before using the network
             */
            void start();

            /**
             * @brief Stop all network services and close sockets
             */
            void stop();

            /**
             * @brief Broadcast a message over UDP to the configured broadcast address and port
             * @param msg The message to broadcast (encoded as a std::string)
             */
            void broadcast(const Message &msg, UdpSendHandler on_done = {});

            /**
             * @brief Asynchronously connect to a TCP server at the specified host and port
             * @param host The hostname or IP address of the server to connect to
             */
            void connect(const std::string &host, uint16_t port, TcpConnectHandler on_connect);

            /**
             * @brief Start listening for incoming TCP connections on the specified port
             * @param port The local port to listen on for incoming TCP connections
             */
            void listen_tcp(uint16_t port, TcpAcceptHandler on_accept);


        private:
            asio::io_context &io_;
            Config cfg_;

            udp::socket udp_socket_;
            udp::endpoint udp_recv_endpoint_;
            std::array<char, 65536> udp_recv_buffer_;
            UdpReceiveHandler receive_handler_;

            std::vector<std::unique_ptr<tcp::acceptor>> acceptors_;

            /**
             * @brief Internal function to start the asynchronous receive loop for UDP messages
             */
            void do_receive_udp();
    };
}
