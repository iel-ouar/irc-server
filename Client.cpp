#include "Client.hpp"
#include <unistd.h> // for close function

Client::Client(int fd) : _socket(fd)
{}

Client::~Client()
{}

//////////////////////////////////////


int Client::getFd() const
{
    return _socket;
}

std::string Client::getBuffer() const
{
    return _buffer;
}

void Client::appendToBuffer(const std::string &data)
{
    _buffer += data;
}

void Client::clearBuffer()
{
    _buffer.clear();
}
