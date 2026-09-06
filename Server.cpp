#include "Server.hpp"
#include <stdexcept>
#include <cstdlib>
#include <sys/socket.h>
#include <netinet/in.h>
#include <cstring>
#include <arpa/inet.h> // for "htons" function
#include <cerrno> // to know what is the error happen
#include <unistd.h>


// Parameterized constructor
Server::Server(const std::string &port, const std::string &password)
{
    if (!_isValid_port(port))
        throw std::invalid_argument("Error: Invalid port.");
    if (password.empty())
        throw std::invalid_argument("Error: Invalid password.");
    _password = password;
    // std::cout << "Server created with port: " << _port << " and password: " << _password << std::endl;
    _server_socket = -1; // Initialize server socket to an invalid value
    _isRunning = false; // Initialize server running state to false
}

// Destructor
Server::~Server()
{}

// methods ////////////////////////////////////////////////////////////////////////////////////////////////
bool Server::_isValid_port(const std::string &port)
{
    if (port.empty() || port.length() > 5)
        return 0;
    for(size_t i = 0; i < port.length(); ++i)
    {
        if (!std::isdigit(port[i]))
            return 0;
    }
    int port_num = std::atoi(port.c_str());
    if (port_num < 1 || port_num > 65535)
        return 0;
    _port = port_num;
    return 1;
}

void Server::_create_socket()
{
    // Create a socket
    _server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (_server_socket < 0)
        throw std::runtime_error("Error: Could not create socket.");
}

void Server::_bind_socket()
{
    sockaddr_in address;
    std::memset(&address, 0, sizeof(address));

    address.sin_family = AF_INET; // tell the kernel to interpret this address as IPv4.
    address.sin_port = htons(_port); 
    address.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(_server_socket, (sockaddr *)&address, sizeof(address)) == -1)
        throw std::runtime_error(std::strerror(errno));
}

void Server::_listen_socket()
{
    if (listen(_server_socket, SOMAXCONN) == -1)
        throw std::runtime_error(std::strerror(errno));
}

void Server::__event_loop()
{
    pollfd serverPoll;
    serverPoll.fd = _server_socket;
    serverPoll.events = POLLIN;
    serverPoll.revents = 0;
    _pollfds.push_back(serverPoll);
    _isRunning = true;
    while (_isRunning)
    {
        int ready = poll(&_pollfds[0], _pollfds.size(), -1);
        if (ready < 0)
            throw std::runtime_error(std::strerror(errno));
        for (size_t i = 0; i < _pollfds.size(); i++)
        {
            if (_pollfds[i].revents & POLLIN) // you must check that 
            {
                if (_pollfds[i].fd == _server_socket)
                {
                    // std::cout << "Connection waiting" << std::endl;
                    _accept_client();
                }
                else
                {
                    _receive_message(_pollfds[i]);
                }
            }
        }   
    } 
}

void Server::_accept_client()
{
    sockaddr_in clientAddress;
    socklen_t length = sizeof(clientAddress);
    int clientFd = accept(_server_socket, (sockaddr *)&clientAddress, &length);
    if (clientFd == -1)
        throw std::runtime_error(std::strerror(errno));
    pollfd clientPoll;
    clientPoll.fd = clientFd;
    clientPoll.events = POLLIN;
    clientPoll.revents = 0;
    _pollfds.push_back(clientPoll);
    _clients.insert(std::make_pair(clientFd, Client(clientFd)));
    std::cout << "client Accept" << std::endl;
}

void Server::_receive_message(pollfd &clientPoll)
{
    char buffer[1025];
    ssize_t n = recv(clientPoll.fd, buffer, 1024, 0);
    if (n < 0)
        throw std::runtime_error(std::strerror(errno));
    if (n == 0)
    {
        _remove_client(clientPoll.fd);
        std::cout << "Our Client is disconnected :( " << std::endl;
        return;
    }
    else
    {
        buffer[n] = '\0';
        std::map<int, Client>::iterator it = _clients.find(clientPoll.fd);
        if (it != _clients.end())
        {
            it->second.appendToBuffer(buffer);
            // std::cout << "getbuffer : " << it->second.getBuffer()<< std::endl;
            _process_client_buffer(it->second);
        }
        // _send_message(clientPoll.fd, "Welcome \n");
    }
}

void Server::_remove_client(int fd)
{
    close(fd);
    std::vector<pollfd>::iterator it = _pollfds.begin();
    for (size_t i = 0; i < _pollfds.size(); i++)
    {
        if (fd == _pollfds[i].fd)
        {
            _pollfds.erase(it);
            break;
        }
        it++;
    }
    _clients.erase(fd);
}

void Server::_send_message(int fd, const std::string &message)
{
    ssize_t n = send(fd, message.c_str(), message.length(), 0);
    if (n < 0)
        throw std::runtime_error(std::strerror(errno));
}

void Server::_process_client_buffer(Client &client)
{
    while (true)
    {
        std::string buffer = client.getBuffer();
        size_t pos = buffer.find("\r\n");
        std::cout << "pos = " << pos << std::endl;
        if (pos == std::string::npos)
            break;
        std::string line = buffer.substr(0, pos);
        std::cout << "the message from client : " << line << std::endl;
        client.eraseFromBuffer(pos + 2);
    }
    
}

void Server::_process_command(Client &client, const std::string &line)
{
    // std::string command;
    // std::vector<std::string> params;
    // _parse_command(line, command, params);
    // Process the command and parameters as needed
}

void Server::_parse_command(const std::string &line, std::string &command, std::vector<std::string> &params)
{
    // size_t pos = line.find(' ');
    // if (pos != std::string::npos)
    // {
    //     command = line.substr(0, pos);
    //     std::string paramString = line.substr(pos + 1);
    //     size_t start = 0;
    //     while (start < paramString.length())
    //     {
    //         size_t end = paramString.find(' ', start);
    //         if (end == std::string::npos)
    //             end = paramString.length();
    //         params.push_back(paramString.substr(start, end - start));
    //         start = end + 1;
    //     }
    // }
    // else
    // {
    //     command = line;
    // }
}

void Server::start()
{
    _create_socket();
    _bind_socket();
    _listen_socket();
    __event_loop();
}
