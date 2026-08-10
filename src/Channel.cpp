#include "Channel.hpp"

#include <algorithm>

Channel::Channel(const std::string& name)
    : name(name), topic(""), key(""), inviteOnly(false), topicRestricted(false), hasLimit(false), userLimit(0) {}

bool Channel::hasMember(const std::string& nick) const {
    return std::find(members.begin(), members.end(), nick) != members.end();
}

bool Channel::isOperator(const std::string& nick) const {
    return std::find(operators.begin(), operators.end(), nick) != operators.end();
}

bool Channel::isInvited(const std::string& nick) const {
    return std::find(invited.begin(), invited.end(), nick) != invited.end();
}

void Channel::addMember(const std::string& nick) {
    if (!hasMember(nick)) {
        members.push_back(nick);
    }
}

void Channel::addOperator(const std::string& nick) {
    if (!isOperator(nick)) {
        operators.push_back(nick);
    }
}

void Channel::addInvite(const std::string& nick) {
    if (!isInvited(nick)) {
        invited.push_back(nick);
    }
}

void Channel::removeMember(const std::string& nick) {
    members.erase(std::remove(members.begin(), members.end(), nick), members.end());
}

void Channel::removeOperator(const std::string& nick) {
    operators.erase(std::remove(operators.begin(), operators.end(), nick), operators.end());
}

void Channel::removeInvite(const std::string& nick) {
    invited.erase(std::remove(invited.begin(), invited.end(), nick), invited.end());
}
