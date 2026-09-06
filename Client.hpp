#pragma once

#include <iostream>


class Client
{
    private:
        int _socket;
        std::string _buffer;

        std::string _nickname;
        std::string _username;

        bool _passAccepted;
        bool _registered;
    public:
        Client(int fd);
        ~Client();

        // methods
        int getFd() const;
        std::string const& getBuffer() const;
        void appendToBuffer(const std::string &data);
        void clearBuffer();
        void eraseFromBuffer(size_t pos);

        // getters for nickname and username
        const std::string &getNickname() const;
        const std::string &getUsername() const;

        // setters for nickname and username
        void setNickname(const std::string &nickname);
        void setUsername(const std::string &username);

        // pass and registration status
        bool isPassAccepted() const;
        bool isRegistered() const;

        // setters for pass and registration status
        void setPassAccepted(bool accepted);
        void setRegistered(bool registered);
};