#ifndef IRC_MESSAGE_HPP
#define IRC_MESSAGE_HPP

#include <string>
#include <vector>

struct IrcMessage
{
    std::string prefix;
    std::string command;
    std::vector<std::string> parameters;
};

#endif
