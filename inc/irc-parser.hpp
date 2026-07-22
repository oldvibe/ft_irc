#ifndef IRC_PARSER_HPP
#define IRC_PARSER_HPP

#include "irc-message.hpp"

#include <string>

enum IrcParseError
{
    IRC_PARSE_OK,
    IRC_PARSE_EMPTY_LINE,
    IRC_PARSE_LINE_TOO_LONG,
    IRC_PARSE_INVALID_BYTE,
    IRC_PARSE_INVALID_PREFIX,
    IRC_PARSE_MISSING_COMMAND,
    IRC_PARSE_INVALID_COMMAND,
    IRC_PARSE_TOO_MANY_PARAMETERS
};

struct IrcParseResult
{
    bool success;
    IrcMessage message;
    IrcParseError error;

    IrcParseResult();
};

class IrcParser
{
public:
    enum
    {
        MAX_LINE_LENGTH = 510,
        MAX_PARAMETERS = 15
    };

    static IrcParseResult parseLine(const std::string &line);
    static std::string normalizeCommand(const std::string &command);
    static const char *errorMessage(IrcParseError error);

private:
    static bool isAsciiLetter(char value);
    static bool isAsciiDigit(char value);
    static bool isValidCommand(const std::string &command);
    static std::string::size_type skipSpaces(const std::string &line,
                                             std::string::size_type position);
};

#endif
