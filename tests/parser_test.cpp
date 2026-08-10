#include <cassert>
#include <iostream>
#include "Parser.hpp"

int main() {
    ParsedMessage msg = Parser::parse("PRIVMSG #chat :hello world");
    assert(msg.command == "PRIVMSG");
    assert(msg.params.size() == 2);
    assert(msg.params[0] == "#chat");
    assert(msg.params[1] == "hello world");

    ParsedMessage prefixed = Parser::parse(":alice!user@host JOIN #chat");
    assert(prefixed.prefix == "alice!user@host");
    assert(prefixed.command == "JOIN");
    assert(prefixed.params.size() == 1);
    assert(prefixed.params[0] == "#chat");

    ParsedMessage trailing = Parser::parse("TOPIC #chan :");
    assert(trailing.params.size() == 2);
    assert(trailing.params[1].empty());

    std::cout << "parser tests passed" << std::endl;
    return 0;
}
