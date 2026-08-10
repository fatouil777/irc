#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>
#include <vector>

class Client {
public:
    explicit Client(int fd);

    int fd;
    std::string nick;
    std::string username;
    std::string realname;
    std::string hostname;
    std::string buffer;
    std::string output;
    bool passwordOk;
    bool registered;
    bool hasNick;
    bool hasUser;
    std::vector<std::string> channels;

    bool isRegistered() const;
    void setRegistered(bool value);
};

#endif
