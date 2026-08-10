#ifndef SERVER_HPP
#define SERVER_HPP

#include <map>
#include <string>
#include <vector>
#include <poll.h>

#include "Parser.hpp"
#include "Client.hpp"
#include "Channel.hpp"

class Server {
public:
    Server(int port, const std::string& password);
    ~Server();

    bool run();

private:
    void setup();
    void handleNewConnection();
    void handleClientInput(int fd);
    void processMessage(Client& client, const ParsedMessage& msg);
    void sendMessage(Client& client, const std::string& message);
    void broadcastToChannel(const Channel& channel, const std::string& message, const Client* sender);
    void removeClient(int fd);
    void updatePollEvents(int fd);
    Client* findClientByNick(const std::string& nick) const;
    Channel* findChannel(const std::string& name);
    void registerClient(Client& client);

    void handlePass(Client& client, const ParsedMessage& msg);
    void handleNick(Client& client, const ParsedMessage& msg);
    void handleUser(Client& client, const ParsedMessage& msg);
    void handleJoin(Client& client, const ParsedMessage& msg);
    void handlePrivmsg(Client& client, const ParsedMessage& msg);
    void handlePart(Client& client, const ParsedMessage& msg);
    void handleKick(Client& client, const ParsedMessage& msg);
    void handleInvite(Client& client, const ParsedMessage& msg);
    void handleTopic(Client& client, const ParsedMessage& msg);
    void handleMode(Client& client, const ParsedMessage& msg);
    void handlePing(Client& client, const ParsedMessage& msg);

    std::string normalizeName(const std::string& input) const;
    std::string trimCRLF(const std::string& input) const;
    std::string toUpper(const std::string& input) const;

    int port_;
    std::string password_;
    int listenFd_;
    bool running_;
    std::vector<pollfd> pollFds_;
    std::map<int, Client*> clients_;
    std::map<std::string, Client*> nickIndex_;
    std::map<std::string, Channel*> channels_;
};

#endif
