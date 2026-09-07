#include "Channel.hpp"
#include "Client.hpp"

Channel::Channel()
    : _inviteOnly(false),
      _topicRestricted(false),
      _hasKey(false),
      _hasUserLimit(false),
      _userLimit(0)
{}

Channel::Channel(const std::string &name)
    : _name(name),
      _inviteOnly(false),
      _topicRestricted(false),
      _hasKey(false),
      _hasUserLimit(false),
      _userLimit(0)
{}

Channel::~Channel() {}

//////////////////////////////////////////////////

const std::string &Channel::getName() const
{
    return _name;
}

// client management
bool Channel::isClientInChannel(int clientFd) const
{
    return _clients.find(clientFd) != _clients.end();
}

void Channel::addClient(Client *client)
{
    if (!client)
        return;
    _clients[client->getFd()] = client;
}

void Channel::removeClient(int clientFd)
{
    _clients.erase(clientFd);
    _operators.erase(clientFd);
    _invitedClients.erase(clientFd);
}

const std::map<int, Client*> &Channel::getClients() const
{
    return _clients;
}

// operator management
void Channel::addOperator(Client *client)
{
    if (!client)
        return;
    _operators[client->getFd()] = client;
}

void Channel::removeOperator(int clientFd)
{
    _operators.erase(clientFd);
}

bool Channel::isClientOperator(int clientFd) const
{
    return _operators.find(clientFd) != _operators.end();
}

bool Channel::hasOperators() const
{
    return !_operators.empty();
}


// topic management
const std::string &Channel::getTopic() const
{
    return _topic;
}

void Channel::setTopic(const std::string &topic)
{
    _topic = topic;
}

// invite-only management
bool Channel::isInvitedOnly() const
{
    return _inviteOnly;
}

void Channel::setInviteOnly(bool value)
{
    _inviteOnly = value;
}

// topic restriction management
bool Channel::isTopicRestricted() const
{
    return _topicRestricted;
}

void Channel::setTopicRestricted(bool value)
{
    _topicRestricted = value;
}

// invite management
void Channel::addInvitedClient(Client *client)
{
    if (!client)
        return;
    _invitedClients[client->getFd()] = client;
}

void Channel::removeInvitedClient(int clientFd)
{
    _invitedClients.erase(clientFd);
}

bool Channel::isClientInvited(int clientFd) const
{
    return _invitedClients.find(clientFd) != _invitedClients.end();
}

// key management
bool Channel::hasKey() const
{
    return _hasKey;
}

const std::string &Channel::getKey() const
{
    return _key;
}

void Channel::setKey(const std::string &key)
{
    _key = key;
    _hasKey = true;
}

void Channel::removeKey()
{
    _hasKey = false;
    _key.clear();
}

// user limit management
bool Channel::hasUserLimit() const
{
    return _hasUserLimit;
}

size_t Channel::getUserLimit() const
{
    return _userLimit;
}

void Channel::setUserLimit(size_t limit)
{
    _userLimit = limit;
    _hasUserLimit = true;
}

void Channel::removeUserLimit()
{
    _hasUserLimit = false;
    _userLimit = 0;
}

// Check if the channel has no clients
bool Channel::isEmpty() const
{
    return _clients.empty();
}

// Get the map of clients in the channel
const std::map<int, Client*> &Channel::getClients() const
{
    return _clients;
}
