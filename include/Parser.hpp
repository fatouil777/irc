#ifndef PARSER_HPP
#define PARSER_HPP

#include <string>
#include <vector>

struct ParsedMessage {
    std::string prefix;
    std::string command;
    std::vector<std::string> params;
};

class Parser {
public:
    static ParsedMessage parse(const std::string& input);
};

#endif
