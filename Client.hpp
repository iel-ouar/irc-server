#pragma once

#include <iostream>


class Client
{
    private:
        int _socket;
        std::string _buffer;
    public:
        Client(int fd);
        ~Client();

        // methods
        int getFd() const;
        std::string getBuffer() const;
        void appendToBuffer(const std::string &data);
        void clearBuffer();
};