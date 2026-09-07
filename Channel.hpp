#pragma once

#include <iostream>
#include <map>
#include <cstddef>

class Client;

class Channel
{
    private:
        std::string _name;
        std::map<int, Client*> _clients; // map of client file descriptors to Client pointers
        std::map<int, Client*> _invitedClients; // map of invited client file descriptors to Client pointers
        std::map<int , Client*> _operators; // map of operator client file descriptors to Client pointers
        std::string _topic;

        bool _inviteOnly; // flag indicating if the channel is invite-only
        bool _topicRestricted; // flag indicating if the topic is restricted to operators only
        bool _hasKey; // flag indicating if the channel has a key (password)
        std::string _key; // the key (password) for the channel

        bool _hasUserLimit; // flag indicating if the channel has a user limit
        size_t _userLimit; // the user limit for the channel
    public:
        Channel();
        Channel(const std::string &name);
        ~Channel();

        const std::string &getName() const;

        // client management
        bool isClientInChannel(int clientFd) const;
        void addClient(Client *client);
        void removeClient(int clientFd);

        // operator management
        void addOperator(Client *client);
        void removeOperator(int clientFd);
        bool isClientOperator(int clientFd) const;
        bool hasOperators() const;

        // topic management
        const std::string &getTopic() const;
        void setTopic(const std::string &topic);

        // invite-only management
        bool isInvitedOnly() const;
        void setInviteOnly(bool value);

        // topic restriction management
        bool isTopicRestricted() const;
        void setTopicRestricted(bool value);

        // invite management
        void addInvitedClient(Client *client);
        void removeInvitedClient(int clientFd);
        bool isClientInvited(int clientFd) const;

        // key management
        bool hasKey() const;
        const std::string &getKey() const;
        void setKey(const std::string &key);
        void removeKey();

        // user limit management
        bool hasUserLimit() const;
        size_t getUserLimit() const;
        void setUserLimit(size_t limit);
        void removeUserLimit();

        // Check if the channel has no clients
        bool isEmpty() const;

        // Get the map of clients in the channel
        const std::map<int, Client*> &getClients() const;
};