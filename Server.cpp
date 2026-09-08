#include "Server.hpp"
#include <stdexcept>
#include <cstdlib>
#include <sys/socket.h>
#include <cstring>
#include <arpa/inet.h> // for "htons" function
#include <cerrno> // to know what is the error happen
#include <unistd.h>
#include <fcntl.h>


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
{
    _cleanup();
}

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

void Server::_setNonBlocking(int fd)
{
    // Set the socket to non-blocking mode,
    // so that the server can handle multiple clients without blocking on any single client.
    if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
        throw std::runtime_error(std::strerror(errno));
}

void Server::_enableReuseAddress()
{
    int opt = 1;
    // Set the socket to reuse address mode, 
    // so that the server can be restarted without waiting for the socket to close.
    if (setsockopt(_server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
        throw std::runtime_error(std::strerror(errno));
}

void Server::_createServerSocket()
{
    // Create server socket
    _server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (_server_socket < 0)
        throw std::runtime_error("Error: Could not create socket.");
    _setNonBlocking(_server_socket);
    _enableReuseAddress();
}

sockaddr_in Server::_createServerAddress()
{
    sockaddr_in address;
    std::memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET; // tell the kernel to interpret this address as IPv4.
    address.sin_port = htons(_port); 
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    return address;
}

void Server::_binderverSocket()
{
    sockaddr_in address = _createServerAddress();

    if (bind(_server_socket, (sockaddr *)&address, sizeof(address)) == -1)
        throw std::runtime_error(std::strerror(errno));
}

void Server::_listen_socket()
{
    if (listen(_server_socket, SOMAXCONN) == -1)
        throw std::runtime_error(std::strerror(errno));
    std::cout << "Server is listening on port " << _port << " ..."<< std::endl;
}

void Server::_addFdToPollfds(int fd)
{
    pollfd pFd;

    pFd.fd = fd;
    pFd.events = POLLIN; // we want to know when the socket is ready to read
    pFd.revents = 0; // we don't care about the events that have occurred yet

    _pollfds.push_back(pFd);
}

void Server::__event_loop()
{
    _addFdToPollfds(_server_socket);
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
                    _acceptNewClient();
                else
                    _receive_message(i);
            }
        }   
    } 
}

void Server::_acceptNewClient()
{
    // sockaddr_in clientAddress;
    // socklen_t length = sizeof(clientAddress);
    int clientFd = accept(_server_socket, NULL, NULL);

    if (clientFd == -1)
        throw std::runtime_error(std::strerror(errno));

    _setNonBlocking(clientFd);

    _addFdToPollfds(clientFd);
    _clients[clientFd] = Client(clientFd);
    std::cout << "New client connected, fd: " << clientFd << std::endl;
}

Client* Server::_getClientByFd(int fd)
{
    std::map<int, Client>::iterator it = _clients.find(fd);
    if (it != _clients.end())
        return &(it->second);
    return NULL;
}

void Server::_receive_message(size_t &i)
{
    int clientFd = _pollfds[i].fd;
    char buffer[1024];

    ssize_t n = recv(clientFd, buffer, sizeof(buffer), 0);

    if (n < 0)
    {
        std::cerr << "Error receiving message from client fd " << clientFd << std::endl;
        _remove_client(i);
        return;
    }
    if (n == 0)
    {
        _remove_client(i);
        return;
    }

    Client* client = _getClientByFd(clientFd);

    std::string data(buffer, n);
    client->appendToBuffer(data);

    _process_client_buffer(clientFd, client->getBuffer());
}

void Server::_removeClientFromChannels(int clientFd)
{
    std::map<std::string, Channel>::iterator it = _channels.begin();

    while (it != _channels.end())
    {
        it->second.removeClient(clientFd);

        if (it->second.isEmpty())
        {
            std::map<std::string, Channel>::iterator toErase = it;
            ++it;
            it = _channels.erase(it);
        }
        else
        {
            _ensureChannelHasOperator(it->second, it->first);
            ++it;
        }
    }
    
}

void Server::_remove_client(size_t &i)
{
    int clientFd = _pollfds[i].fd;
    std::cout << "Client disconnected, fd = " << clientFd << std::endl;

    _removeClientFromChannels(clientFd);
    
    close(clientFd);
    _clients.erase(clientFd);
    _pollfds.erase(_pollfds.begin() + i);

    if (i > 0)
        i--;
}


void Server::_process_client_buffer(int clientFd, std::string &clientBuffer)
{
    size_t pos = 0;

    while ((pos = clientBuffer.find("\n")) != std::string::npos)
    {
        std::string line = clientBuffer.substr(0, pos);

        clientBuffer.erase(0, pos + 1); // Remove the processed line from the buffer

        if (!line.empty() && line.back() == '\r')
            line.pop_back(); // Remove the carriage return if present
        
        Command cmd = parseCommand(line);

        _process_command(clientFd, cmd);
    }
    
}

void Server::_sendServerReply(int clientFd, const std::string &replyCode, const std::string &replyMessage, const std::string &replyText)
{
    std::string response = ":server " + replyCode + " " + replyMessage + " :" + replyText + "\r\n";
    _sendToClinet(clientFd, response);
}

void Server::_sendToClinet(int clientFd, const std::string &message)
{
    if (send(clientFd, message.c_str(), message.length(), 0) < 0)
        throw std::runtime_error(std::strerror(errno));
}

std::string Server::_getReplyNickname(Client &client)
{
    if (client.getNickname().empty())
        return "*";

    return client.getNickname();
}

void Server::_process_command(int clientFd, const Command &cmd)
{
    if (cmd.cmd.empty())
        return;
    
    if (cmd.cmd == "PING")
        _handlePing(clientFd, cmd);
    else if (cmd.cmd == "PASS")
        _handlePass(clientFd, cmd);
    else if (cmd.cmd == "NICK")
        _handleNick(clientFd, cmd);
    else if (cmd.cmd == "USER")
        _handleUser(clientFd, cmd);
    else if (cmd.cmd == "JOIN")
        _handleJoin(clientFd, cmd);
    else if (cmd.cmd == "PART")
        _handlePart(clientFd, cmd);
    else if (cmd.cmd == "PRIVMSG")
        _handlePrivmsg(clientFd, cmd);
    else if (cmd.cmd == "KICK")
        _handleKick(clientFd, cmd);
    else if (cmd.cmd == "INVITE")
        _handleInvite(clientFd, cmd);
    else if (cmd.cmd == "TOPIC")
        _handleTopic(clientFd, cmd);
    else if (cmd.cmd == "MODE")
        _handleMode(clientFd, cmd);
    else
    {
        Client *client = _getClientByFd(clientFd);
        std::string replyNick = "*";

        if (client)
            replyNick = _getReplyNickname(*client);
        
        _sendServerReply(clientFd, "421", replyNick + " " + cmd.cmd, "Unknown command");
    }
}

void Server::_handlePing(int clientFd, const Command &cmd)
{
    if (cmd.params.empty())
    {
        _sendToClinet(clientFd, "PONG :\r\n");
        return;
    }

    // that is a simple implementation of the PING command, 
    // which is used to check if the client is still connected to the server.
    // The server responds with a PONG message, which includes the same parameter that was sent in the PING command.
    // This allows the client to verify that it is still connected to the server and that the server is responsive.
    std::string response = "PONG :" + cmd.params[0] + "\r\n";
    _sendToClinet(clientFd, response);
}

void Server::_tryToRegisterClient(int clientFd)
{
    Client *client = _getClientByFd(clientFd);

    if (!client)
        return;

    if (!client->isRegistered() && client->isPassAccepted() && !client->getNickname().empty() && !client->getUsername().empty())
    {
        client->setRegistered(true);
        std::string nick = client->getNickname();

        // send welcome messages to the client
        _sendServerReply(clientFd, "001", nick, "Welcome to ft_irc, " + nick);

        // send server information to the client
        _sendServerReply(clientFd, "002", nick, "Your host is ft_irc, running version 1.0");

        // send server creation date to the client
        _sendServerReply(clientFd, "003", nick, "This server was created today");

        // send server capabilities to the client
        _sendToClinet(clientFd, ":server 004 " + nick + "ft_irc 1.0 - itkol\r\n");
    }
}

void Server::_handlePass(int clientFd, const Command &cmd)
{
    Client *client = _getClientByFd(clientFd);

    if (!client)
        return;

    if (cmd.params.empty())
    {
        _sendServerReply(clientFd, "461", client->getNickname() + " PASS", "Not enough parameters");
        return;
    }

    if (client->isRegistered())
    {
        _sendServerReply(clientFd, "462", _getReplyNickname(*client), "You may not reregister");
        return;
    }
    
    if (cmd.params[0] != _password)
    {
        _sendServerReply(clientFd, "464", "*", "Password incorrect");
        return;
    }

    client->setPassAccepted(true);

    std::cout << "PASS accepted for client fd: " << clientFd << std::endl;

    _tryToRegisterClient(clientFd);
}

bool Server::_isChannelTarget(const std::string &channelName) const
{
    if (channelName.empty())
        return false;

    char firstChar = channelName[0];
    return (firstChar == '#' || firstChar == '&' || firstChar == '+' || firstChar == '!');
}

bool Server::_isValidChannelName(const std::string &channelName) const
{
    if (channelName.length() < 2)
        return false;

    char firstChar = channelName[0];

    if (firstChar != '#' && firstChar != '&' && firstChar != '+' && firstChar != '!')
        return false;

    // Check for invalid characters in the channel name
    for (size_t i = 1; i < channelName.length(); ++i)
    {
        char c = channelName[i];
        if (c == ' ' || c == ',' || c == ':' || c == 7) // 7 is the ASCII code for the bell character
            return false;
    }

    return true;
}

void Server::_handlePrivmsg(int clientFd, const Command &cmd)
{
    Client *clientSender = _getClientByFd(clientFd);

    if (!clientSender)
        return;

    if (!clientSender->isRegistered())
    {
        _sendServerReply(clientFd, "451", "*", "You have not registered");
        return;
    }

    std::string senderNick = clientSender->getNickname();

    if (cmd.params.empty())
    {
        // If no parameters are provided, send an error reply to the client
        _sendServerReply(clientFd, "411", senderNick, " No recipient given (PRIVMSG)");
        return;
    }

    if (cmd.params.size() < 2 || cmd.params[1].empty())
    {
        // If the message text is empty, send an error reply to the client
        _sendServerReply(clientFd, "412", senderNick, "No text to send");
        return;
    }

    std::string target = cmd.params[0];

    bool isTargetChannel = _isChannelTarget(target);

    if (isTargetChannel && !_isValidChannelName(target))
    {
        _sendServerReply(clientFd, "403", senderNick + " " + target, "No such channel");
        return;
    }

    std::string message = cmd.params[1];

    if (isTargetChannel)
        _handlePrivmsgToChannel(target, clientSender, message, clientFd, senderNick);
    else
        _handlePrivmsgToClient(target, clientSender, message, clientFd, senderNick);
}

void Server::_handlePrivmsgToChannel(const std::string &channelName, Client *clientSender, const std::string &message, int clientFd, const std::string &senderNick)
{
    std::map<std::string, Channel>::iterator it = _channels.find(channelName);

    if (it == _channels.end())
    {
        _sendServerReply(clientFd, "401", senderNick + " " + channelName, "No such nick/channel");
        return;
    }

    Channel &channel = it->second;

    if (!channel.isClientInChannel(clientFd))
    {
        _sendServerReply(clientFd, "442", senderNick + " " + channelName, "You're not on that channel");
        return;
    }

    std::string channelMessage = ":" + senderNick + " PRIVMSG " + channelName + " :" + message + "\r\n";
    // Broadcast the message to all clients in the channel
    _broadcastToChannel(channel, channelMessage, clientSender);
}

void Server::_broadcastToChannel(Channel &channel, const std::string &message, Client *clientSender)
{
    const std::map<int, Client*> &clientsInChannel = channel.getClients();

    std::map<int, Client*>::const_iterator it;
    for (it = clientsInChannel.begin(); it != clientsInChannel.end(); ++it)
    {
        int clientFd = it->first;
        Client *client = it->second;

        if (client && client != clientSender) // Don't send the message back to the sender
            _sendToClinet(clientFd, message);
    }
}

Client *Server::_getClientByNickname(const std::string &nickname)
{
    std::map<int, Client>::iterator it;


    for (it = _clients.begin(); it != _clients.end(); ++it)
    {
        if (toUpper(it->second.getNickname()) == toUpper(nickname))
            return &(it->second);
    }
    return NULL;
}


void Server::_sendPrivateMessage(const Client &sender, const Client &receiver, const std::string &message)
{
    std::string senderNick = sender.getNickname();
    std::string receiverNick = receiver.getNickname();

    std::string privateMessage = ":" + senderNick + " PRIVMSG " + receiverNick + " :" + message + "\r\n";

    _sendToClinet(receiver.getFd(), privateMessage);
}

void Server::_handlePrivmsgToClient(const std::string &targetNick, Client *clientSender, const std::string &message, int clientFd, const std::string &senderNick)
{
    Client *targetClient = _getClientByNickname(targetNick);

    if (!targetClient || !targetClient->isRegistered())
    {
        _sendServerReply(clientFd, "401", senderNick + " " + targetNick, "No such nick/channel");
        return;
    }

    _sendPrivateMessage(*clientSender, *targetClient, message);
}

void Server::_handleNick(int clientFd, const Command &cmd)
{
    Client *client = _getClientByFd(clientFd);

    if (!client)
        return;

    std::string replyNick = _getReplyNickname(*client);

    if (cmd.params.empty())
    {
        _sendServerReply(clientFd, "431", replyNick, "No nickname given");
        return;
    }

    std::string newNickname = cmd.params[0];

    if (!_isValidNickname(newNickname))
    {
        _sendServerReply(clientFd, "432", replyNick + " " + newNickname, "Erroneous nickname");
        return;
    }

    if (_isNicknameInUse(newNickname, clientFd))
    {
        _sendServerReply(clientFd, "433", replyNick + " " + newNickname, "Nickname is already in use");
        return;
    }

    std::string oldNickname = client->getNickname();
    bool wasRegistered = client->isRegistered();

    if (wasRegistered && oldNickname != newNickname)
    {
        std::string nickChangeMessage = ":" + oldNickname + " NICK :" + newNickname + "\r\n";
        _sendToClinet(clientFd, nickChangeMessage);
    }

    client->setNickname(newNickname);

    std::cout << "Nick set for fd: " << clientFd << ": " << newNickname << std::endl;

    _tryToRegisterClient(clientFd);
}

bool Server::_isValidNickname(const std::string &nickname) const
{
    if (nickname.empty() || nickname.length() > 9)
        return false;

    char firstChar = nickname[0];

    if (std::isdigit(firstChar))
        return false;

    for (size_t i = 0; i < nickname.length(); ++i)
    {
        char c = nickname[i];

        // if (!std::isalnum(c) && c != '-' && c != '_')
        //     return false;
        // Check for invalid characters in the nickname
        if (c == ' ' || c == ',' || c == '*' || c == '?' ||
            c == '!' || c == '@' || c == '.' || c == ':')
            return (false);
    }

    return true;
}

bool Server::_isNicknameInUse(const std::string &nickname, int clientFd) const
{
    std::map<int, Client>::const_iterator it;

    for (it = _clients.begin(); it != _clients.end(); ++it)
    {
        if (it->first != clientFd && toUpper(it->second.getNickname()) == toUpper(nickname))
            return true;
    }
    return false;
}


void Server::_handleUser(int clientFd, const Command &cmd)
{
    Client *client = _getClientByFd(clientFd);

    if (!client)
        return;

    if (client->isRegistered())
    {
        _sendServerReply(clientFd, "462", _getReplyNickname(*client), "You may not reregister");
        return;
    }

    if (cmd.params.size() < 4)
    {
        _sendServerReply(clientFd, "461", _getReplyNickname(*client) + " USER", "Not enough parameters");
        return;
    }

    std::string username = cmd.params[0];
    client->setUsername(username);
    std::cout << "USER set for fd " << clientFd << ": " << username << std::endl;

    _tryToRegisterClient(clientFd);
}

void Server::_handleJoin(int clientFd, const Command &cmd)
{
    Client *client = _getClientByFd(clientFd);

    if (!client)
        return;

    if (!client->isRegistered())
    {
        _sendServerReply(clientFd, "451", "*", "You have not registered");
        return;
    }

    std::string replyNick = _getReplyNickname(*client);

    if (cmd.params.empty())
    {
        _sendServerReply(clientFd, "461", replyNick + " JOIN", "Not enough parameters");
        return;
    }

    std::string channelName = cmd.params[0];

    if (!_isValidChannelName(channelName))
    {
        _sendServerReply(clientFd, "403", replyNick + " " + channelName, "No such channel");
        return;
    }

    bool channelExists = (_channels.find(channelName) != _channels.end());
    if (!channelExists)
    {
        // Create a new channel if it doesn't exist
        _channels[channelName] = Channel(channelName);
    }

    Channel &channel = _channels[channelName];
    if (channel.isClientInChannel(clientFd))
    {
        // _sendServerReply(clientFd, "443", replyNick + " " + channelName, "is already on channel");
        return;
    }

    if (channel.isInvitedOnly() && !channel.isClientInvited(clientFd))
    {
        _sendServerReply(clientFd, "473", replyNick + " " + channelName, "Cannot join channel (+i)");
        return;
    }

    if (channel.hasKey())
    {
        if (cmd.params.size() < 2 || cmd.params[1] != channel.getKey())
        {
            _sendServerReply(clientFd, "475", replyNick + " " + channelName, "Cannot join channel (+k)");
            return;
        }
    }

    if (channel.hasUserLimit() && channel.getClients().size() >= channel.getUserLimit())
    {
        _sendServerReply(clientFd, "471", replyNick + " " + channelName, "Cannot join channel (+l)");
        return;
    }

    channel.addClient(client);

    if (!channelExists)
    {
        // If the channel was just created, set the client as the operator
        channel.addOperator(client);
    }

    std::string joinMessage = ":" + client->getNickname() + " JOIN " + channelName + "\r\n";

    channel.removeInvitedClient(clientFd);
    _broadcastToChannel(channel, joinMessage, NULL);
    
    if (channel.getTopic().empty())
    {
        _sendToClinet(clientFd, ":server 332 " + client->getNickname() 
                    + " " + channelName + " :No topic is set\r\n");
    }
    else
    {
        _sendToClinet(clientFd, ":server 332 " + client->getNickname() 
                    + " " + channelName + " :" + channel.getTopic() + "\r\n");
    }

    _sendNamesList(clientFd, *client, channel);
}

void Server::_sendNamesList(int clientFd, const Client &client, Channel &channel)
{
    std::string namesList;
    const std::map<int, Client*> &clientsInChannel = channel.getClients();

    std::map<int, Client*>::const_iterator it;

    for ( it = clientsInChannel.begin(); it != clientsInChannel.end(); ++it)
    {
        Client *channelClient = it->second;
        if (!channelClient)
            continue;
        if (channel.isClientOperator(channelClient->getFd()))
            namesList += "@";
        namesList += channelClient->getNickname() + " ";
    }

    namesList += "\r\n";
    _sendToClinet(clientFd, ":server 353 " + client.getNickname() + " = " + channel.getName() + " :" + namesList);

    _sendServerReply(clientFd, ":server 366 ", client.getNickname() + " " + channel.getName(), " :End of /NAMES list");
}

void Server::_ensureChannelHasOperator(Channel &channel, const std::string &channelName)
{
    if (channel.isEmpty())
        return;
    
    if(channel.hasOperators())
        return;
    
    const std::map<int, Client*> &clientsInChannel = channel.getClients();

    if(clientsInChannel.empty())
        return;
    
    Client *newOperator = clientsInChannel.begin()->second;
    if (newOperator)
    {
        channel.addOperator(newOperator);
        std::string modeMessage = ":server MODE " + channelName + " +o " + newOperator->getNickname() + "\r\n";
        _broadcastToChannel(channel, modeMessage, NULL);
    }
}

void Server::_handlePart(int clientFd, const Command &cmd)
{
    Client *client = _getClientByFd(clientFd);

    if (!client)
        return;

    if (!client->isRegistered())
    {
        _sendServerReply(clientFd, "451", "*", "You have not registered");
        return;
    }

    std::string replyNick = _getReplyNickname(*client);

    if (cmd.params.empty())
    {
        _sendServerReply(clientFd, "461", replyNick + " PART", "Not enough parameters");
        return;
    }

    std::string channelName = cmd.params[0];

    std::map<std::string, Channel>::iterator it = _channels.find(channelName);

    if (it == _channels.end())
    {
        _sendServerReply(clientFd, "403", replyNick + " " + channelName, "No such channel");
        return;
    }

    Channel &channel = it->second;

    if (!channel.isClientInChannel(clientFd))
    {
        _sendServerReply(clientFd, "442", replyNick + " " + channelName, "You're not on that channel");
        return;
    }

    std::string partMessage = ":" + replyNick + " PART " + channelName;

    if (cmd.params.size() > 1 && !cmd.params[1].empty())
        partMessage += " :" + cmd.params[1];

    partMessage += "\r\n";
    
    _broadcastToChannel(channel, partMessage, NULL);

    channel.removeClient(clientFd);
    
    if (channel.isEmpty())
        _channels.erase(channelName);
    else
        _ensureChannelHasOperator(channel, channelName);
}

void Server::_handleKick(int clientFd, const Command &cmd)
{
    Client *client = _getClientByFd(clientFd);

    if (!client)
        return;

    if (!client->isRegistered())
    {
        _sendServerReply(clientFd, "451", "*", "You have not registered");
        return;
    }

    std::string replyNick = _getReplyNickname(*client);

    if (cmd.params.size() < 2)
    {
        _sendServerReply(clientFd, "461", replyNick + " KICK", "Not enough parameters");
        return;
    }

    std::string channelName = cmd.params[0];
    std::string targetNick = cmd.params[1];
    std::string reason;
    if (cmd.params.size() > 2)
        reason = cmd.params[2];
    
    if (!_isValidChannelName(channelName))
    {
        _sendServerReply(clientFd, "403", replyNick + " " + channelName, "No such channel");
        return;
    }

    std::map<std::string, Channel>::iterator it = _channels.find(channelName);

    if (it == _channels.end())
    {
        _sendServerReply(clientFd, "403", replyNick + " " + channelName, "No such channel");
        return;
    }

    Channel &channel = it->second;

    if (!channel.isClientInChannel(clientFd))
    {
        _sendServerReply(clientFd, "442", replyNick + " " + channelName, "You're not on that channel");
        return;
    }

    if (!channel.isClientOperator(clientFd))
    {
        _sendServerReply(clientFd, "482", replyNick + " " + channelName, "You're not channel operator");
        return;
    }

    Client *targetClient = _getClientByNickname(targetNick);

    if (!targetClient)
    {
        _sendServerReply(clientFd, "441", replyNick + " " + targetNick , "No such nick/channel");
        return;
    }

    if (!channel.isClientInChannel(targetClient->getFd()))
    {
        _sendServerReply(clientFd, "441", replyNick + " " + targetNick + " " + channelName , "They aren't on that channel");
        return;
    }

    std::string kickMessage = ":" + replyNick + " KICK " + channelName + " " + targetNick;

    if (!reason.empty())
        kickMessage += " :" + reason;

    kickMessage += "\r\n";

    _broadcastToChannel(channel, kickMessage, NULL);

    channel.removeClient(targetClient->getFd());

    if (channel.isEmpty())
        _channels.erase(channelName);
    else
        _ensureChannelHasOperator(channel, channelName);
}

void Server::_handleInvite(int clientFd, const Command &cmd)
{
    Client *client = _getClientByFd(clientFd);

    if (!client)
        return;

    if (!client->isRegistered())
    {
        _sendServerReply(clientFd, "451", "*", "You have not registered");
        return;
    }

    std::string replyNick = _getReplyNickname(*client);

    if (cmd.params.size() < 2)
    {
        _sendServerReply(clientFd, "461", replyNick + " INVITE", "Not enough parameters");
        return;
    }

    std::string targetNick = cmd.params[0];
    std::string channelName = cmd.params[1];

    if (!_isValidChannelName(channelName))
    {
        _sendServerReply(clientFd, "403", replyNick + " " + channelName, "No such channel");
        return;
    }
    
    Client *targetClient = _getClientByNickname(targetNick);
    
    if (!targetClient)
    {
        _sendServerReply(clientFd, "401", replyNick + " " + targetNick , "No such nick/channel");
        return;
    }

    std::map<std::string, Channel>::iterator it = _channels.find(channelName);

    if (it == _channels.end())
    {
        _sendServerReply(clientFd, "403", replyNick + " " + channelName, "No such channel");
        return;
    }

    Channel &channel = it->second;

    if (!channel.isClientInChannel(clientFd))
    {
        _sendServerReply(clientFd, "442", replyNick + " " + channelName, "You're not on that channel");
        return;
    }

    if (!channel.isClientOperator(clientFd))
    {
        _sendServerReply(clientFd, "482", replyNick + " " + channelName, "You're not channel operator");
        return;
    }

    if (channel.isClientInChannel(targetClient->getFd()))
    {
        _sendServerReply(clientFd, "443", replyNick + " " + targetNick + " " + channelName , "is already on channel");
        return;
    }

    channel.addInvitedClient(targetClient);

    std::string senderMsg = ":server 341 " + replyNick + " " + targetNick + " " + channelName + "\r\n";
    std::string inviteMessage = ":" + replyNick + " INVITE " + targetNick + " :" + channelName + "\r\n";

    _sendToClinet(clientFd, senderMsg);
    _sendToClinet(targetClient->getFd(), inviteMessage);
}

void Server::_handleTopic(int clientFd, const Command &cmd)
{
    Client *client = _getClientByFd(clientFd);

    if (!client)
        return;

    if (!client->isRegistered())
    {
        _sendServerReply(clientFd, "451", "*", "You have not registered");
        return;
    }

    std::string replyNick = _getReplyNickname(*client);

    if (cmd.params.empty())
    {
        _sendServerReply(clientFd, "461", replyNick + " TOPIC", "Not enough parameters");
        return;
    }

    std::string channelName = cmd.params[0];

    if (!_isValidChannelName(channelName))
    {
        _sendServerReply(clientFd, "403", replyNick + " " + channelName, "No such channel");
        return;
    }

    std::map<std::string, Channel>::iterator it = _channels.find(channelName);

    if (it == _channels.end())
    {
        _sendServerReply(clientFd, "403", replyNick + " " + channelName, "No such channel");
        return;
    }

    Channel &channel = it->second;

    if (!channel.isClientInChannel(clientFd))
    {
        _sendServerReply(clientFd, "442", replyNick + " " + channelName, "You're not on that channel");
        return;
    }

    std::string topic = channel.getTopic();
    std::string message;

    if (cmd.params.size() == 1)
    {
        if (topic.empty())
            message = ":server 331 " + replyNick + " " + channelName + " :No topic is set\r\n";
        else
            message = ":server 332 " + replyNick + " " + channelName + " :" + topic + "\r\n";
        _sendToClinet(clientFd, message);
    }
    else
    {
        if (channel.isTopicRestricted() && !channel.isClientOperator(clientFd))
        {
            _sendServerReply(clientFd, "482", replyNick + " " + channelName, "You're not channel operator");
            return;
        }

        std::string newTopic = cmd.params[1];
        channel.setTopic(newTopic);

        message = ":" + replyNick + " TOPIC " + channelName + " :" + newTopic + "\r\n";
        _broadcastToChannel(channel, message, NULL);
    }
}

void Server::_handleMode(int clientFd, const Command &cmd)
{
    Client *client = _getClientByFd(clientFd);

    if (!client)
        return;

    if (!client->isRegistered())
    {
        _sendServerReply(clientFd, "451", "*", "You have not registered");
        return;
    }

    std::string replyNick = _getReplyNickname(*client);

    if (cmd.params.empty())
    {
        _sendServerReply(clientFd, "461", replyNick + " MODE", "Not enough parameters");
        return;
    }

    std::string channelName = cmd.params[0];

    if (!_isValidChannelName(channelName))
    {
        _sendServerReply(clientFd, "403", replyNick + " " + channelName, "No such channel");
        return;
    }

    std::map<std::string, Channel>::iterator it = _channels.find(channelName);

    if (it == _channels.end())
    {
        _sendServerReply(clientFd, "403", replyNick + " " + channelName, "No such channel");
        return;
    }

    Channel &channel = it->second;

    if (cmd.params.size() == 1)
    {
        std::string modes = "+";
        std::string modeParams;

        if (channel.isInvitedOnly())
            modes += "i";
        if (channel.isTopicRestricted())
            modes += "t";
        if (channel.hasKey())
        {
            modes += "k";
            modeParams += " " + channel.getKey();
        }
        if (channel.hasUserLimit())
        {
            modes += "l";
            modeParams += " " + std::to_string(channel.getUserLimit());
        }

        _sendToClinet(clientFd, ":server 324 " + replyNick + " " + channelName + " " + modes + modeParams + "\r\n");
        return;
    }

    if (!channel.isClientInChannel(clientFd))
    {
        _sendServerReply(clientFd, "442", replyNick + " " + channelName, "You're not on that channel");
        return;
    }

    if (!channel.isClientOperator(clientFd))
    {
        _sendServerReply(clientFd, "482", replyNick + " " + channelName, "You're not channel operator");
        return;
    }

    std::string modeString = cmd.params[1];
    char currentSign = '\0';
    char lastOutputSign = '\0';
    std::string appliedModes;
    std::string appliedParams;
    size_t paramIndex = 2;

    for (size_t i = 0; i < modeString.length(); ++i)
    {
        char mode = modeString[i];

        if (mode == '+' || mode == '-')
        {
            currentSign = mode;
            continue;
        }

        if (currentSign == '\0')
        {
            _sendServerReply(clientFd, "472", replyNick + " " + std::string(1, mode), "is unknown mode char to me");
            continue;
        }

        if (mode == 'i')
            _applyInviteOnlyMode(channel, currentSign, appliedModes, lastOutputSign);
        else if (mode == 't')
            _applyTopicRestrictedMode(channel, currentSign, appliedModes, lastOutputSign);
        else if (mode == 'o')
        {
            _applyOperatorMode(clientFd, cmd, channel, channelName, replyNick,
                currentSign, paramIndex, appliedModes, lastOutputSign ,appliedParams);
        }
        else if (mode == 'k')
        {
            _applyKeyMode(clientFd, cmd, channel, replyNick,
                currentSign, paramIndex, appliedModes, lastOutputSign ,appliedParams);
        }
        else if (mode == 'l')
        {
            _applyLimitMode(clientFd, cmd, channel, replyNick,
                currentSign, paramIndex, appliedModes, lastOutputSign ,appliedParams);
        }
        else
        {
            _sendServerReply(clientFd, "472", replyNick + " " + std::string(1, mode),
                        "is unknown mode char to me");
        }
    }

    if (!appliedModes.empty())
    {
        std::string modeMessage = ":" + replyNick + " MODE " + channelName + " " + appliedModes + appliedParams + "\r\n";
        _broadcastToChannel(channel, modeMessage, NULL);
    }
}

void Server::_appendAppliedMode(std::string &appliedModes, char &lastOutputSign, char sing , char mode) const
{
    if (lastOutputSign != sing)
    {
        appliedModes += sing;
        lastOutputSign = sing;
    }
    appliedModes += mode;
}

void Server::_applyInviteOnlyMode(Channel &channel, char currentSign, std::string &appliedModes,char lastOutputSign) const
{
    if (currentSign == '+' && !channel.isInvitedOnly())
    {
        channel.setInviteOnly(true);
        _appendAppliedMode(appliedModes, lastOutputSign, '+', 'i');
    }
    else if (currentSign == '-' && channel.isInvitedOnly())
    {
        channel.setInviteOnly(false);
        _appendAppliedMode(appliedModes, lastOutputSign, '-', 'i');
    }
}

void Server::_applyTopicRestrictedMode(Channel &channel, char currentSign, std::string &appliedModes,char lastOutputSign) const
{
    if (currentSign == '+' && !channel.isTopicRestricted())
    {
        channel.setTopicRestricted(true);
        _appendAppliedMode(appliedModes, lastOutputSign, '+', 't');
    }
    else if (currentSign == '-' && channel.isTopicRestricted())
    {
        channel.setTopicRestricted(false);
        _appendAppliedMode(appliedModes, lastOutputSign, '-', 't');
    }
}

void Server::_applyOperatorMode(int clientFd, const Command &cmd, Channel &channel, const std::string &channelName,
    const std::string &replyNick, char currentSign, size_t &paramIndex, std::string &appliedModes, char &lastOutputSign, std::string &appliedParams)
{
    if (paramIndex >= cmd.params.size())
    {
        _sendServerReply(clientFd, "461", replyNick + " MODE", "Not enough parameters");
        return;
    }

    std::string targetNick = cmd.params[paramIndex++];

    Client *targetClient = _getClientByNickname(targetNick);

    if (!targetClient || !targetClient->isRegistered())
    {
        _sendServerReply(clientFd, "401", replyNick + " " + targetNick, "No such nick/channel");
        return;
    }

    if (!channel.isClientInChannel(targetClient->getFd()))
    {
        _sendServerReply(clientFd, "441", replyNick + " " + targetNick + " " + channelName, "They aren't on that channel");
        return;
    }

    if (currentSign == '+' && !channel.isClientOperator(targetClient->getFd()))
    {
        channel.addOperator(targetClient);
        _appendAppliedMode(appliedModes, lastOutputSign, '+', 'o');
        appliedParams += " " + targetNick;
    }
    else if (currentSign == '-' && channel.isClientOperator(targetClient->getFd()))
    {
        channel.removeOperator(targetClient->getFd());
        _appendAppliedMode(appliedModes, lastOutputSign, '-', 'o');
        appliedParams += " " + targetNick;
    }
}

void Server::_applyKeyMode(int clientFd, const Command &cmd, Channel &channel, const std::string &replyNick,
    char currentSign, size_t &paramIndex, std::string &appliedModes, char &lastOutputSign, std::string &appliedParams)
{
    if (currentSign == '+')
    {
        if (paramIndex >= cmd.params.size())
        {
            _sendServerReply(clientFd, "461", replyNick + " MODE", "Not enough parameters");
            return;
        }

        std::string newKey = cmd.params[paramIndex++];

        if (newKey.empty())
        {
            _sendServerReply(clientFd, "461", replyNick + " MODE", "Not enough parameters");
            return;
        }

        if (!channel.hasKey() || channel.getKey() != newKey)
        {
            channel.setKey(newKey);
            _appendAppliedMode(appliedModes, lastOutputSign, '+', 'k');
            appliedParams += " " + newKey;
        }

    }
    else if (currentSign == '-' && channel.hasKey())
    {
        channel.removeKey();
        _appendAppliedMode(appliedModes, lastOutputSign, '-', 'k');
    }
}

void Server::_applyLimitMode(int clientFd, const Command &cmd, Channel &channel, const std::string &replyNick,
    char currentSign, size_t &paramIndex, std::string &appliedModes, char &lastOutputSign, std::string &appliedParams)
{
    if (currentSign == '+')
    {
        if (paramIndex >= cmd.params.size())
        {
            _sendServerReply(clientFd, "461", replyNick + " MODE", "Not enough parameters");
            return;
        }

        std::string limitValue = cmd.params[paramIndex++];

        size_t limit = 0;

        if (!_parseUserLimit(limitValue, limit))
        {
            _sendServerReply(clientFd, "461", replyNick + " MODE", "Invalid limit");
            return;
        }

        if (!channel.hasUserLimit() || channel.getUserLimit() != limit)
        {
            channel.setUserLimit(limit);
            _appendAppliedMode(appliedModes, lastOutputSign, '+', 'l');
            appliedParams += " " + limitValue;
        }
    }
    else if (currentSign == '-' && channel.hasUserLimit())
    {
        channel.removeUserLimit();
        _appendAppliedMode(appliedModes, lastOutputSign, '-', 'l');
    }
}

bool Server::_parseUserLimit(const std::string &value, size_t &limit) const
{
    if (value.empty())
        return false;
    
    for (size_t i = 0; i < value.length(); ++i)
    {
        if (!std::isdigit(value[i]))
            return false;
    }

    errno = 0;
    char *endptr = NULL;
    long parsedValue = std::strtol(value.c_str(), &endptr, 10);

    if (errno == ERANGE || endptr == value.c_str() || *endptr != '\0' || parsedValue < 0)
        return false;

    limit = static_cast<size_t>(parsedValue);
    return true;
}

void Server::_cleanup()
{
    bool serverFdClosed = false;

    for (size_t i = 0; i < _pollfds.size(); ++i)
    {
        int fd = _pollfds[i].fd;

        if (fd == _server_socket)
            serverFdClosed = true;
        
        close(fd);
    }

    if (!serverFdClosed && _server_socket != -1)
        close(_server_socket);
    
    _pollfds.clear();
    _channels.clear();
    _clients.clear();
    _server_socket = -1;
}

void Server::start()
{
    _createServerSocket();
    _binderverSocket();
    _listen_socket();
    __event_loop();
}
