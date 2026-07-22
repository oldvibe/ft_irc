#include "../inc/irc-parser.hpp"

IrcParseResult::IrcParseResult() : success(false), error(IRC_PARSE_EMPTY_LINE) {}

bool IrcParser::isAsciiLetter(char value)
{
    return (value >= 'A' && value <= 'Z')
        || (value >= 'a' && value <= 'z');
}

bool IrcParser::isAsciiDigit(char value)
{
    return value >= '0' && value <= '9';
}

bool IrcParser::isValidCommand(const std::string &command)
{
    std::string::size_type index;

    if (command.size() == 3 && isAsciiDigit(command[0])
        && isAsciiDigit(command[1]) && isAsciiDigit(command[2]))
        return true;
    if (command.empty())
        return false;
    for (index = 0; index < command.size(); ++index)
    {
        if (!isAsciiLetter(command[index]))
            return false;
    }
    return true;
}

std::string::size_type IrcParser::skipSpaces(const std::string &line, std::string::size_type position)
{
    while (position < line.size() && line[position] == ' ')
        ++position;
    return position;
}

std::string IrcParser::normalizeCommand(const std::string &command)
{
    std::string normalized(command);

    for (std::string::size_type index = 0; index < normalized.size(); ++index)
    {
        if (normalized[index] >= 'a' && normalized[index] <= 'z')
        {
            normalized[index] = static_cast<char>(normalized[index]
                                                  - 'a' + 'A');
        }
    }
    return normalized;
}

IrcParseResult IrcParser::parseLine(const std::string &line)
{
    IrcParseResult result;
    std::string::size_type position;
    std::string::size_type end;
    std::string command;

    if (line.size() > MAX_LINE_LENGTH)
    {
        result.error = IRC_PARSE_LINE_TOO_LONG;
        return result;
    }
    for (std::string::size_type index = 0; index < line.size(); ++index)
    {
        if (line[index] == '\0' || line[index] == '\r' || line[index] == '\n')
        {
            result.error = IRC_PARSE_INVALID_BYTE;
            return result;
        }
    }

    position = skipSpaces(line, 0);
    if (position == line.size())
    {
        result.error = IRC_PARSE_EMPTY_LINE;
        return result;
    }

    if (line[position] == ':')
    {
        const std::string::size_type prefixStart = position + 1;

        end = line.find(' ', prefixStart);
        if (end == std::string::npos)
        {
            result.error = prefixStart == line.size()
                ? IRC_PARSE_INVALID_PREFIX : IRC_PARSE_MISSING_COMMAND;
            return result;
        }
        if (end == prefixStart
            || line.find(':', prefixStart) < end)
        {
            result.error = IRC_PARSE_INVALID_PREFIX;
            return result;
        }
        result.message.prefix = line.substr(prefixStart, end - prefixStart);
        position = skipSpaces(line, end);
        if (position == line.size())
        {
            result.error = IRC_PARSE_MISSING_COMMAND;
            return result;
        }
    }

    end = line.find(' ', position);
    if (end == std::string::npos)
        end = line.size();
    command = line.substr(position, end - position);
    if (!isValidCommand(command))
    {
        result.error = command.empty()
            ? IRC_PARSE_MISSING_COMMAND : IRC_PARSE_INVALID_COMMAND;
        return result;
    }
    result.message.command = normalizeCommand(command);
    position = end;

    while ((position = skipSpaces(line, position)) < line.size())
    {
        if (result.message.parameters.size() >= MAX_PARAMETERS)
        {
            result.error = IRC_PARSE_TOO_MANY_PARAMETERS;
            return result;
        }
        if (line[position] == ':')
        {
            result.message.parameters.push_back(line.substr(position + 1));
            position = line.size();
        }
        else
        {
            end = line.find(' ', position);
            if (end == std::string::npos)
                end = line.size();
            result.message.parameters.push_back(
                line.substr(position, end - position));
            position = end;
        }
    }

    result.success = true;
    result.error = IRC_PARSE_OK;
    return result;
}

const char *IrcParser::errorMessage(IrcParseError error)
{
    switch (error)
    {
        case IRC_PARSE_OK:
            return "no parse error";
        case IRC_PARSE_EMPTY_LINE:
            return "empty IRC line";
        case IRC_PARSE_LINE_TOO_LONG:
            return "IRC line exceeds 510 bytes";
        case IRC_PARSE_INVALID_BYTE:
            return "IRC line contains NUL, CR, or LF";
        case IRC_PARSE_INVALID_PREFIX:
            return "invalid IRC prefix";
        case IRC_PARSE_MISSING_COMMAND:
            return "IRC command is missing";
        case IRC_PARSE_INVALID_COMMAND:
            return "IRC command must contain letters or exactly three digits";
        case IRC_PARSE_TOO_MANY_PARAMETERS:
            return "IRC message has more than 15 parameters";
    }
    return "unknown parse error";
}
