#include "Parser.hpp"

#include <cctype>

namespace {

std::string trimLeadingSpaces(const std::string& input) {
    std::string::size_type i = 0;
    while (i < input.size() && std::isspace(static_cast<unsigned char>(input[i]))) {
        ++i;
    }
    return input.substr(i);
}

}

ParsedMessage Parser::parse(const std::string& input) {
    ParsedMessage message;
    std::string data = input;

    if (data.empty()) {
        return message;
    }

    if (!data.empty() && data[0] == ':') {
        std::string::size_type spacePos = data.find(' ');
        if (spacePos == std::string::npos) {
            message.prefix = data.substr(1);
            return message;
        }
        message.prefix = data.substr(1, spacePos - 1);
        data = data.substr(spacePos + 1);
    }

    data = trimLeadingSpaces(data);
    if (data.empty()) {
        return message;
    }

    std::string::size_type spacePos = data.find(' ');
    if (spacePos == std::string::npos) {
        message.command = data;
        return message;
    }

    message.command = data.substr(0, spacePos);
    data = data.substr(spacePos + 1);
    data = trimLeadingSpaces(data);

    while (!data.empty()) {
        if (data[0] == ':') {
            message.params.push_back(data.substr(1));
            break;
        }

        std::string::size_type nextSpace = data.find(' ');
        if (nextSpace == std::string::npos) {
            message.params.push_back(data);
            break;
        }
        message.params.push_back(data.substr(0, nextSpace));
        data = data.substr(nextSpace + 1);
        data = trimLeadingSpaces(data);
    }

    return message;
}
