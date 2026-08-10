#ifndef CHANNEL_HPP
#define CHANNEL_HPP

#include <string>
#include <vector>

class Channel {
public:
    explicit Channel(const std::string& name);

    std::string name;
    std::string topic;
    std::string key;
    bool inviteOnly;
    bool topicRestricted;
    bool hasLimit;
    int userLimit;
    std::vector<std::string> members;
    std::vector<std::string> operators;
    std::vector<std::string> invited;

    bool hasMember(const std::string& nick) const;
    bool isOperator(const std::string& nick) const;
    bool isInvited(const std::string& nick) const;
    void addMember(const std::string& nick);
    void addOperator(const std::string& nick);
    void addInvite(const std::string& nick);
    void removeMember(const std::string& nick);
    void removeOperator(const std::string& nick);
    void removeInvite(const std::string& nick);
};

#endif
