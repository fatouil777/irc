#include "Client.hpp"

Client::Client(int fd) : fd(fd), passwordOk(false), registered(false), hasNick(false), hasUser(false) {}

bool Client::isRegistered() const {
    return registered;
}

void Client::setRegistered(bool value) {
    registered = value;
}
