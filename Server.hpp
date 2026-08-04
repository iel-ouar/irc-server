#pragma once

#include <iostream>
#include <vector>
#include <poll.h>
#include <map>
#include "Client.hpp"

class Server
{
    private:
        std::string _password;
        int _port;
        int _server_socket;
        bool _isRunning;
        bool _isValid_port(const std::string &port);
        void _create_socket();
        void _bind_socket();
        void _listen_socket();
        void __event_loop();
        void _accept_client();
        void _receive_message(pollfd &clientPoll);
        std::vector<pollfd> _pollfds;
        std::map<int, Client> _clients;
        void _remove_client(int fd);
        void _send_message(int fd, const std::string &message);
    public:
        Server(const std::string &port, const std::string &password); // parameterized constructor
        ~Server(); // destructor

    // methods to start and stop the server
    void start();
    // void stop();
};