#include "IrcBot.hpp"

#include <cstring>
#include <cstdlib>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

IrcBot::IrcBot(int socketFd, const std::string &password,
               const std::string &channel, const std::string &nick)
    : _socketFd(socketFd), _password(password), _channel(channel),
      _nick(nick), _joined(false)
{
}

std::string IrcBot::numberToString(unsigned int value)
{
    std::string result;

    do
    {
        result.insert(result.begin(), static_cast<char>('0' + value % 10));
        value /= 10;
    }
    while (value != 0);
    return result;
}

bool IrcBot::sendLine(int socketFd, const std::string &line)
{
    const std::string wire = line + "\r\n";
    std::string::size_type sent = 0;

    while (sent < wire.size())
    {
        const ssize_t result = send(socketFd, wire.data() + sent,
                                    wire.size() - sent, 0);

        if (result <= 0)
            return false;
        sent += static_cast<std::string::size_type>(result);
    }
    return true;
}

int IrcBot::connectToServer(const std::string &host, unsigned short port)
{
    struct addrinfo hints;
    struct addrinfo *results = 0;
    struct addrinfo *current;
    const std::string service = numberToString(port);
    int socketFd = -1;

    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host.c_str(), service.c_str(), &hints, &results) != 0)
        return -1;
    for (current = results; current != 0; current = current->ai_next)
    {
        socketFd = socket(current->ai_family, current->ai_socktype,
                          current->ai_protocol);
        if (socketFd == -1)
            continue;
        if (connect(socketFd, current->ai_addr, current->ai_addrlen) == 0)
            break;
        close(socketFd);
        socketFd = -1;
    }
    freeaddrinfo(results);
    return socketFd;
}

bool IrcBot::registerWithServer()
{
    return sendLine(_socketFd, "PASS " + _password)
        && sendLine(_socketFd, "NICK " + _nick)
        && sendLine(_socketFd,
                    "USER " + _nick + " 0 * :ft_irc helper bot");
}

bool IrcBot::run()
{
    char buffer[512];
    ssize_t received;

    while ((received = recv(_socketFd, buffer, sizeof(buffer), 0)) > 0)
    {
        _pending.append(buffer, static_cast<std::string::size_type>(received));
        if (!processPending())
            return false;
    }
    return received == 0;
}

bool IrcBot::processPending()
{
    std::string::size_type delimiter;

    while ((delimiter = _pending.find("\r\n")) != std::string::npos)
    {
        const std::string line = _pending.substr(0, delimiter);

        _pending.erase(0, delimiter + 2);
        if (!handleLine(line))
            return false;
    }
    return true;
}

bool IrcBot::handleLine(const std::string &line)
{
    if (line.compare(0, 5, "PING ") == 0)
        return sendLine(_socketFd, "PONG " + line.substr(5));
    if (!_joined && line.find(" 001 ") != std::string::npos)
    {
        _joined = true;
        return sendLine(_socketFd, "JOIN " + _channel);
    }
    return handleCommand(line);
}

bool IrcBot::handleCommand(const std::string &line)
{
    const std::string marker = " PRIVMSG " + _channel + " :";
    const std::string::size_type command = line.find(marker);

    if (command == std::string::npos)
        return true;
    const std::string text = line.substr(command + marker.size());

    if (text == "!help")
        return say("commands: !help, !roll, !echo <text>");
    if (text == "!roll")
    {
        const int roll = std::rand() % 6 + 1;

        return say("rolled "
                   + numberToString(static_cast<unsigned int>(roll))
                   + " (1-6)");
    }
    if (text.compare(0, 6, "!echo ") == 0)
        return say(text.substr(6));
    return true;
}

bool IrcBot::say(const std::string &message)
{
    return sendLine(_socketFd, "PRIVMSG " + _channel + " :"
                    + message.substr(0, 400));
}
