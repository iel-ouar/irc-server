#pragma once

#include <iostream>
#include <vector>
#include <poll.h>
#include <map>
#include <netinet/in.h>
#include "Client.hpp"
#include "Command.hpp"
#include "Channel.hpp"

class Server
{
    private:
        std::string _password;
        int _port;
        int _server_socket;
        bool _isRunning;
        bool _isValid_port(const std::string &port);
        void _createServerSocket();
        void _setNonBlocking(int fd);
        void _enableReuseAddress();
        sockaddr_in _createServerAddress();
        void _binderverSocket();
        void _listen_socket();
        void __event_loop();
        void _acceptNewClient();
        void _receive_message(size_t &i);
        std::vector<pollfd> _pollfds;
        void _addFdToPollfds(int fd);
        std::map<int, Client> _clients;
        void _remove_client(size_t &i);
        Client* _getClientByFd(int fd);
        Client* _getClientByNickname(const std::string &nickname);
        // manage the command received from the client
        void _process_client_buffer(int clientFd, std::string &clientBuffer);
        void _process_command(int clientFd, const Command &cmd);
        // handle the command received from the client
        void _handlePing(int clientFd, const Command &cmd);
        void _handlePass(int clientFd, const Command &cmd);
        void _handleNick(int clientFd, const Command &cmd);
        void _handleUser(int clientFd, const Command &cmd);
        void _handleJoin(int clientFd, const Command &cmd);
        void _handlePart(int clientFd, const Command &cmd);
        void _handlePrivmsg(int clientFd, const Command &cmd);
        void _handleQuit(int clientFd, const Command &cmd);
        void _handleKick(int clientFd, const Command &cmd);
        void _handleInvite(int clientFd, const Command &cmd);
        void _handleTopic(int clientFd, const Command &cmd);
        void _handleMode(int clientFd, const Command &cmd);
        void _tryToRegisterClient(int clientFd);

        // send server reply to the client
        void _sendServerReply(int clientFd, const std::string &replyCode, const std::string &replyMessage, const std::string &replyText);
        std::string _getReplyNickname(Client &client);
        void _sendToClinet(int clientFd, const std::string &message);
        void _sendPrivateMessage(const Client &sender, const Client &receiver, const std::string &message);
        bool _isValidNickname(const std::string &nickname) const;
        bool _isNicknameInUse(const std::string &nickname, int clientFd) const;

        // manage channels
        std::map<std::string, Channel> _channels;
        bool _isChannelTarget(const std::string &target) const;
        bool _isValidChannelName(const std::string &channelName) const;
        void _handlePrivmsgToChannel(const std::string &channelName, Client *clientSender, const std::string &message, int clientFd, const std::string &senderNick);
        void _handlePrivmsgToClient(const std::string &targetNick, Client *clientSender, const std::string &message, int clientFd, const std::string &senderNick);
        void _broadcastToChannel(Channel &channel, const std::string &message, Client *clientSender);
        void _sendNamesList(int clientFd, const Client &client, Channel &channel);
        void _ensureChannelHasOperator(Channel &channel, const std::string &channelName);

        void _applyInviteOnlyMode(Channel &channel, char currentSign, std::string &appliedModes,char lastOutputSign) const;
        void _applyTopicRestrictedMode(Channel &channel, char currentSign, std::string &appliedModes,char lastOutputSign) const;
        void _applyOperatorMode(int clientFd, const Command &cmd, Channel &channel , const std::string &channelName,
                                const std::string &replyNick, char currentSign, size_t &paramIndex,
                                std::string &appliedModes,char &lastOutputSign,std::string &appliedParams);
        
        void _applyKeyMode(int clientFd, const Command &cmd, Channel &channel,
                        const std::string &replyNick, char currentSign, size_t &paramIndex,
                        std::string &appliedModes, char &lastOutputSign, std::string &appliedParams);

        void _applyLimitMode(int clientFd, const Command &cmd, Channel &channel, const std::string &replyNick,
                        char currentSign, size_t &paramIndex, std::string &appliedModes,
                        char &lastOutputSign, std::string &appliedParams);
        void _sendNamesList(int clientFd, const Client &client, Channel &channel);
        void _appendAppliedMode(std::string &appliedModes, char &lastOutputSign, char sing , char mode) const;
        bool _parseUserLimit(const std::string &value, size_t &limit) const;
        void _removeClientFromChannels(int clientFd);
        void _cleanup();
    public:
        Server(const std::string &port, const std::string &password); // parameterized constructor
        ~Server(); // destructor

    // methods to start and stop the server
    void start();
    // void stop();
};