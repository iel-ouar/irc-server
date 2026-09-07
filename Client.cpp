#include "Client.hpp"
#include <unistd.h> // for close function

Client::Client(int fd) : _fd(fd) , _passAccepted(false), _registered(false)
{}

Client::~Client()
{}

//////////////////////////////////////


int Client::getFd() const
{
    return _fd;
}

// Buffer management methods
std::string & Client::getBuffer()
{
    return _buffer;
}

void Client::appendToBuffer(const std::string &data)
{
    _buffer += data;
}

// Getters and setters for nickname and username
const std::string &Client::getNickname() const
{
    return _nickname;
}

const std::string &Client::getUsername() const
{
    return _username;
}

void Client::setNickname(const std::string &nickname)
{
    _nickname = nickname;
}

void Client::setUsername(const std::string &username)
{
    _username = username;
}

// Getters and setters for pass and registration status
bool Client::isPassAccepted() const
{
    return _passAccepted;
}

bool Client::isRegistered() const
{
    return _registered;
}

void Client::setPassAccepted(bool accepted)
{
    _passAccepted = accepted;
}

void Client::setRegistered(bool registered)
{
    _registered = registered;
}