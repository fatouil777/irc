#include "Server.hpp"

#include <arpa/inet.h>
#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sstream>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

Server::Server(int port, const std::string& password)
    : port_(port), password_(password), listenFd_(-1), running_(false) {}

Server::~Server() {
    for (std::map<int, Client*>::iterator it = clients_.begin(); it != clients_.end(); ++it) {
        delete it->second;
    }
    clients_.clear();
    for (std::map<std::string, Channel*>::iterator it = channels_.begin(); it != channels_.end(); ++it) {
        delete it->second;
    }
    channels_.clear();
    if (listenFd_ >= 0) {
        close(listenFd_);
    }
}

bool Server::run() {
    setup();
    running_ = true;
    while (running_) {
        int ret = poll(&pollFds_[0], pollFds_.size(), -1);
        if (ret < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::cerr << "poll error" << std::endl;
            return false;
        }

        for (size_t i = 0; i < pollFds_.size(); ++i) {
            if (pollFds_[i].revents & POLLIN) {
                if (pollFds_[i].fd == listenFd_) {
                    handleNewConnection();
                } else {
                    handleClientInput(pollFds_[i].fd);
                }
            }
        }
    }
    return true;
}

void Server::setup() {
    listenFd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd_ < 0) {
        throw std::runtime_error("socket failed");
    }
    int opt = 1;
    setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    fcntl(listenFd_, F_SETFL, O_NONBLOCK);

    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port_);

    if (bind(listenFd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        throw std::runtime_error("bind failed");
    }
    if (listen(listenFd_, 128) < 0) {
        throw std::runtime_error("listen failed");
    }

    pollfd pfd;
    pfd.fd = listenFd_;
    pfd.events = POLLIN;
    pfd.revents = 0;
    pollFds_.push_back(pfd);
}

void Server::handleNewConnection() {
    sockaddr_in clientAddr;
    socklen_t addrLen = sizeof(clientAddr);
    int clientFd = accept(listenFd_, reinterpret_cast<sockaddr*>(&clientAddr), &addrLen);
    if (clientFd < 0) {
        return;
    }
    fcntl(clientFd, F_SETFL, O_NONBLOCK);

    Client* client = new Client(clientFd);
    clients_[clientFd] = client;
    pollfd pfd;
    pfd.fd = clientFd;
    pfd.events = POLLIN;
    pfd.revents = 0;
    pollFds_.push_back(pfd);
}

void Server::handleClientInput(int fd) {
    char buffer[512];
    std::memset(buffer, 0, sizeof(buffer));
    ssize_t received = recv(fd, buffer, sizeof(buffer) - 1, 0);
    if (received <= 0) {
        removeClient(fd);
        return;
    }

    std::map<int, Client*>::iterator it = clients_.find(fd);
    if (it == clients_.end()) {
        return;
    }

    Client& client = *it->second;
    client.buffer.append(buffer, static_cast<std::size_t>(received));

    std::string::size_type pos;
    while ((pos = client.buffer.find('\n')) != std::string::npos) {
        std::string line = client.buffer.substr(0, pos);
        client.buffer.erase(0, pos + 1);
        line = trimCRLF(line);
        if (line.empty()) {
            continue;
        }
        ParsedMessage parsed = Parser::parse(line);
        processMessage(client, parsed);
    }
}

void Server::processMessage(Client& client, const ParsedMessage& msg) {
    if (msg.command.empty()) {
        return;
    }

    std::string command = toUpper(msg.command);
    if (command == "PASS") {
        handlePass(client, msg);
    } else if (command == "NICK") {
        handleNick(client, msg);
    } else if (command == "USER") {
        handleUser(client, msg);
    } else if (command == "JOIN") {
        handleJoin(client, msg);
    } else if (command == "PRIVMSG") {
        handlePrivmsg(client, msg);
    } else if (command == "PART") {
        handlePart(client, msg);
    } else if (command == "KICK") {
        handleKick(client, msg);
    } else if (command == "INVITE") {
        handleInvite(client, msg);
    } else if (command == "TOPIC") {
        handleTopic(client, msg);
    } else if (command == "MODE") {
        handleMode(client, msg);
    } else if (command == "PING") {
        handlePing(client, msg);
    } else {
        sendMessage(client, ":ircserv 421 " + client.nick + " " + msg.command + " :Unknown command\r\n");
    }
}

void Server::sendMessage(Client& client, const std::string& message) {
    if (client.fd < 0) {
        return;
    }
    client.output += message;
    if (!client.output.empty()) {
        send(client.fd, client.output.c_str(), client.output.size(), 0);
        client.output.clear();
    }
}

void Server::broadcastToChannel(const Channel& channel, const std::string& message, const Client* sender) {
    for (std::vector<std::string>::const_iterator it = channel.members.begin(); it != channel.members.end(); ++it) {
        Client* target = findClientByNick(*it);
        if (target && target != sender) {
            sendMessage(*target, message);
        }
    }
}

void Server::removeClient(int fd) {
    std::map<int, Client*>::iterator it = clients_.find(fd);
    if (it == clients_.end()) {
        return;
    }
    delete it->second;
    clients_.erase(it);
    for (std::vector<pollfd>::iterator pIt = pollFds_.begin(); pIt != pollFds_.end(); ++pIt) {
        if (pIt->fd == fd) {
            pollFds_.erase(pIt);
            break;
        }
    }
    close(fd);
}

void Server::updatePollEvents(int fd) {
    (void)fd;
}

Client* Server::findClientByNick(const std::string& nick) const {
    std::map<std::string, Client*>::const_iterator it = nickIndex_.find(nick);
    if (it != nickIndex_.end()) {
        return it->second;
    }
    return 0;
}

Channel* Server::findChannel(const std::string& name) {
    std::map<std::string, Channel*>::iterator it = channels_.find(name);
    if (it != channels_.end()) {
        return it->second;
    }
    return 0;
}

void Server::registerClient(Client& client) {
    if (!client.passwordOk || !client.hasNick || !client.hasUser) {
        return;
    }
    if (client.isRegistered()) {
        return;
    }
    client.setRegistered(true);
    sendMessage(client, ":ircserv 001 " + client.nick + " :Welcome to ft_irc\r\n");
}

void Server::handlePass(Client& client, const ParsedMessage& msg) {
    if (msg.params.empty()) {
        sendMessage(client, ":ircserv 461 " + client.nick + " PASS :Not enough parameters\r\n");
        return;
    }
    if (msg.params[0] == password_) {
        client.passwordOk = true;
    } else {
        sendMessage(client, ":ircserv 464 " + client.nick + " :Password incorrect\r\n");
    }
    registerClient(client);
}

void Server::handleNick(Client& client, const ParsedMessage& msg) {
    if (msg.params.empty()) {
        sendMessage(client, ":ircserv 431 " + client.nick + " :No nickname given\r\n");
        return;
    }
    std::string nick = normalizeName(msg.params[0]);
    if (nick.empty()) {
        sendMessage(client, ":ircserv 432 " + client.nick + " " + msg.params[0] + " :Erroneous nickname\r\n");
        return;
    }

    if (!client.nick.empty() && nickIndex_.find(nick) != nickIndex_.end()) {
        sendMessage(client, ":ircserv 433 " + client.nick + " " + nick + " :Nickname already in use\r\n");
        return;
    }

    if (!client.nick.empty()) {
        nickIndex_.erase(client.nick);
    }
    client.nick = nick;
    client.hasNick = true;
    nickIndex_[nick] = &client;
    registerClient(client);
}

void Server::handleUser(Client& client, const ParsedMessage& msg) {
    if (msg.params.size() < 4) {
        sendMessage(client, ":ircserv 461 " + client.nick + " USER :Not enough parameters\r\n");
        return;
    }
    client.username = msg.params[0];
    client.realname = msg.params[3];
    client.hasUser = true;
    registerClient(client);
}

void Server::handleJoin(Client& client, const ParsedMessage& msg) {
    if (!client.isRegistered()) {
        sendMessage(client, ":ircserv 451 " + client.nick + " :You have not registered\r\n");
        return;
    }
    if (msg.params.empty()) {
        sendMessage(client, ":ircserv 461 " + client.nick + " JOIN :Not enough parameters\r\n");
        return;
    }

    std::string channelName = normalizeName(msg.params[0]);
    if (channelName.empty() || channelName[0] != '#') {
        sendMessage(client, ":ircserv 403 " + client.nick + " " + channelName + " :No such channel\r\n");
        return;
    }

    Channel* channel = findChannel(channelName);
    if (!channel) {
        channel = new Channel(channelName);
        channels_[channelName] = channel;
        channel->addMember(client.nick);
        channel->addOperator(client.nick);
    } else {
        if (channel->inviteOnly && !channel->isInvited(client.nick)) {
            sendMessage(client, ":ircserv 473 " + client.nick + " " + channelName + " :Cannot join channel (+i)\r\n");
            return;
        }
        if (!channel->key.empty() && (msg.params.size() < 2 || msg.params[1] != channel->key)) {
            sendMessage(client, ":ircserv 475 " + client.nick + " " + channelName + " :Cannot join channel (+k)\r\n");
            return;
        }
        if (channel->hasLimit && static_cast<int>(channel->members.size()) >= channel->userLimit) {
            sendMessage(client, ":ircserv 471 " + client.nick + " " + channelName + " :Cannot join channel (+l)\r\n");
            return;
        }
        channel->addMember(client.nick);
    }

    std::string joinMsg = ":" + client.nick + " JOIN " + channelName + "\r\n";
    for (std::vector<std::string>::const_iterator it = channel->members.begin(); it != channel->members.end(); ++it) {
        Client* target = findClientByNick(*it);
        if (target) {
            sendMessage(*target, joinMsg);
        }
    }
}

void Server::handlePrivmsg(Client& client, const ParsedMessage& msg) {
    if (!client.isRegistered()) {
        sendMessage(client, ":ircserv 451 " + client.nick + " :You have not registered\r\n");
        return;
    }
    if (msg.params.size() < 2) {
        sendMessage(client, ":ircserv 411 " + client.nick + " :No recipient given\r\n");
        return;
    }
    std::string target = msg.params[0];
    std::string text = msg.params[1];
    std::string full = ":" + client.nick + " PRIVMSG " + target + " :" + text + "\r\n";
    Client* recipient = findClientByNick(target);
    if (recipient) {
        sendMessage(*recipient, full);
        return;
    }
    Channel* channel = findChannel(target);
    if (channel) {
        for (std::vector<std::string>::iterator it = channel->members.begin(); it != channel->members.end(); ++it) {
            Client* member = findClientByNick(*it);
            if (member && member != &client) {
                sendMessage(*member, full);
            }
        }
        return;
    }
    sendMessage(client, ":ircserv 401 " + client.nick + " " + target + " :No such nick/channel\r\n");
}

void Server::handlePart(Client& client, const ParsedMessage& msg) {
    if (!client.isRegistered()) {
        sendMessage(client, ":ircserv 451 " + client.nick + " :You have not registered\r\n");
        return;
    }
    if (msg.params.empty()) {
        sendMessage(client, ":ircserv 461 " + client.nick + " PART :Not enough parameters\r\n");
        return;
    }
    Channel* channel = findChannel(msg.params[0]);
    if (!channel || !channel->hasMember(client.nick)) {
        sendMessage(client, ":ircserv 442 " + client.nick + " " + msg.params[0] + " :You're not on that channel\r\n");
        return;
    }
    channel->removeMember(client.nick);
    channel->removeOperator(client.nick);
    std::string partMsg = ":" + client.nick + " PART " + msg.params[0] + "\r\n";
    for (std::vector<std::string>::iterator it = channel->members.begin(); it != channel->members.end(); ++it) {
        Client* target = findClientByNick(*it);
        if (target) {
            sendMessage(*target, partMsg);
        }
    }
}

void Server::handleKick(Client& client, const ParsedMessage& msg) {
    if (!client.isRegistered()) {
        sendMessage(client, ":ircserv 451 " + client.nick + " :You have not registered\r\n");
        return;
    }
    if (msg.params.size() < 2) {
        sendMessage(client, ":ircserv 461 " + client.nick + " KICK :Not enough parameters\r\n");
        return;
    }
    Channel* channel = findChannel(msg.params[0]);
    if (!channel || !channel->hasMember(client.nick)) {
        sendMessage(client, ":ircserv 442 " + client.nick + " " + msg.params[0] + " :You're not on that channel\r\n");
        return;
    }
    if (!channel->isOperator(client.nick)) {
        sendMessage(client, ":ircserv 482 " + client.nick + " " + msg.params[0] + " :You're not channel operator\r\n");
        return;
    }
    Client* target = findClientByNick(msg.params[1]);
    if (!target || !channel->hasMember(target->nick)) {
        sendMessage(client, ":ircserv 441 " + client.nick + " " + msg.params[1] + " " + msg.params[0] + " :They aren't on that channel\r\n");
        return;
    }
    channel->removeMember(target->nick);
    channel->removeOperator(target->nick);
    std::string kickMsg = ":" + client.nick + " KICK " + msg.params[0] + " " + target->nick + "\r\n";
    for (std::vector<std::string>::iterator it = channel->members.begin(); it != channel->members.end(); ++it) {
        Client* member = findClientByNick(*it);
        if (member) {
            sendMessage(*member, kickMsg);
        }
    }
}

void Server::handleInvite(Client& client, const ParsedMessage& msg) {
    if (!client.isRegistered()) {
        sendMessage(client, ":ircserv 451 " + client.nick + " :You have not registered\r\n");
        return;
    }
    if (msg.params.size() < 2) {
        sendMessage(client, ":ircserv 461 " + client.nick + " INVITE :Not enough parameters\r\n");
        return;
    }
    Channel* channel = findChannel(msg.params[1]);
    if (!channel) {
        sendMessage(client, ":ircserv 403 " + client.nick + " " + msg.params[1] + " :No such channel\r\n");
        return;
    }
    if (!channel->isOperator(client.nick)) {
        sendMessage(client, ":ircserv 482 " + client.nick + " " + msg.params[1] + " :You're not channel operator\r\n");
        return;
    }
    Client* target = findClientByNick(msg.params[0]);
    if (!target) {
        sendMessage(client, ":ircserv 401 " + client.nick + " " + msg.params[0] + " :No such nick/channel\r\n");
        return;
    }
    channel->addInvite(target->nick);
    sendMessage(*target, ":ircserv 341 " + client.nick + " " + target->nick + " " + msg.params[1] + "\r\n");
}

void Server::handleTopic(Client& client, const ParsedMessage& msg) {
    if (!client.isRegistered()) {
        sendMessage(client, ":ircserv 451 " + client.nick + " :You have not registered\r\n");
        return;
    }
    if (msg.params.empty()) {
        sendMessage(client, ":ircserv 461 " + client.nick + " TOPIC :Not enough parameters\r\n");
        return;
    }
    Channel* channel = findChannel(msg.params[0]);
    if (!channel) {
        sendMessage(client, ":ircserv 403 " + client.nick + " " + msg.params[0] + " :No such channel\r\n");
        return;
    }
    if (msg.params.size() == 1) {
        if (channel->topic.empty()) {
            sendMessage(client, ":ircserv 331 " + client.nick + " " + msg.params[0] + " :No topic is set\r\n");
        } else {
            sendMessage(client, ":ircserv 332 " + client.nick + " " + msg.params[0] + " :" + channel->topic + "\r\n");
        }
        return;
    }
    if (channel->topicRestricted && !channel->isOperator(client.nick)) {
        sendMessage(client, ":ircserv 482 " + client.nick + " " + msg.params[0] + " :You're not channel operator\r\n");
        return;
    }
    channel->topic = msg.params[1];
    std::string topicMsg = ":" + client.nick + " TOPIC " + msg.params[0] + " :" + channel->topic + "\r\n";
    for (std::vector<std::string>::iterator it = channel->members.begin(); it != channel->members.end(); ++it) {
        Client* member = findClientByNick(*it);
        if (member) {
            sendMessage(*member, topicMsg);
        }
    }
}

void Server::handleMode(Client& client, const ParsedMessage& msg) {
    if (!client.isRegistered()) {
        sendMessage(client, ":ircserv 451 " + client.nick + " :You have not registered\r\n");
        return;
    }
    if (msg.params.empty()) {
        sendMessage(client, ":ircserv 461 " + client.nick + " MODE :Not enough parameters\r\n");
        return;
    }
    Channel* channel = findChannel(msg.params[0]);
    if (!channel) {
        sendMessage(client, ":ircserv 403 " + client.nick + " " + msg.params[0] + " :No such channel\r\n");
        return;
    }
    if (msg.params.size() == 1) {
        sendMessage(client, ":ircserv 324 " + client.nick + " " + msg.params[0] + " :\r\n");
        return;
    }
    if (!channel->isOperator(client.nick)) {
        sendMessage(client, ":ircserv 482 " + client.nick + " " + msg.params[0] + " :You're not channel operator\r\n");
        return;
    }
    std::string mode = msg.params[1];
    if (mode == "+i") {
        channel->inviteOnly = true;
    } else if (mode == "-i") {
        channel->inviteOnly = false;
    } else if (mode == "+t") {
        channel->topicRestricted = true;
    } else if (mode == "-t") {
        channel->topicRestricted = false;
    } else if (mode == "+k") {
        if (msg.params.size() < 3) {
            sendMessage(client, ":ircserv 461 " + client.nick + " MODE :Not enough parameters\r\n");
            return;
        }
        channel->key = msg.params[2];
    } else if (mode == "-k") {
        channel->key.clear();
    } else if (mode == "+o") {
        if (msg.params.size() < 3) {
            sendMessage(client, ":ircserv 461 " + client.nick + " MODE :Not enough parameters\r\n");
            return;
        }
        channel->addOperator(msg.params[2]);
    } else if (mode == "-o") {
        if (msg.params.size() < 3) {
            sendMessage(client, ":ircserv 461 " + client.nick + " MODE :Not enough parameters\r\n");
            return;
        }
        channel->removeOperator(msg.params[2]);
    } else if (mode == "+l") {
        if (msg.params.size() < 3) {
            sendMessage(client, ":ircserv 461 " + client.nick + " MODE :Not enough parameters\r\n");
            return;
        }
        channel->hasLimit = true;
        channel->userLimit = std::atoi(msg.params[2].c_str());
    } else if (mode == "-l") {
        channel->hasLimit = false;
        channel->userLimit = 0;
    }
    std::string modeMsg = ":" + client.nick + " MODE " + msg.params[0] + " " + mode + "\r\n";
    for (std::vector<std::string>::iterator it = channel->members.begin(); it != channel->members.end(); ++it) {
        Client* member = findClientByNick(*it);
        if (member) {
            sendMessage(*member, modeMsg);
        }
    }
}

void Server::handlePing(Client& client, const ParsedMessage& msg) {
    if (msg.params.empty()) {
        sendMessage(client, ":ircserv 409 " + client.nick + " :No origin specified\r\n");
        return;
    }
    sendMessage(client, ":ircserv PONG ircserv " + msg.params[0] + "\r\n");
}

std::string Server::normalizeName(const std::string& input) const {
    std::string out = input;
    if (!out.empty() && out[0] == ':') {
        out.erase(0, 1);
    }
    return out;
}

std::string Server::trimCRLF(const std::string& input) const {
    std::string out = input;
    if (!out.empty() && out[out.size() - 1] == '\r') {
        out.erase(out.size() - 1);
    }
    return out;
}

std::string Server::toUpper(const std::string& input) const {
    std::string out = input;
    for (std::string::size_type i = 0; i < out.size(); ++i) {
        out[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[i])));
    }
    return out;
}
