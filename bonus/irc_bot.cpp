#include "IrcBot.hpp"

#include <csignal>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <unistd.h>

namespace
{
bool parsePort(const char *text, unsigned short &port)
{
    char *end = 0;
    const long value = std::strtol(text, &end, 10);

    if (*text == '\0' || *end != '\0' || value < 1 || value > 65535)
        return false;
    port = static_cast<unsigned short>(value);
    return true;
}
}

int main(int argc, char **argv)
{
    unsigned short port;

    if (argc != 5 && argc != 6)
    {
        std::cerr << "Usage: " << argv[0]
                  << " <host> <port> <password> <#channel> [nick]" << std::endl;
        return 1;
    }
    if (!parsePort(argv[2], port) || argv[4][0] != '#')
    {
        std::cerr << "Invalid port or channel" << std::endl;
        return 1;
    }
    std::signal(SIGPIPE, SIG_IGN);
    std::srand(static_cast<unsigned int>(std::time(0)));

    const int socketFd = IrcBot::connectToServer(argv[1], port);
    if (socketFd == -1)
    {
        std::cerr << "Could not connect to " << argv[1] << ':' << argv[2]
                  << std::endl;
        return 1;
    }

    IrcBot bot(socketFd, argv[3], argv[4],
               argc == 6 ? argv[5] : "helperbot");
    const bool ok = bot.registerWithServer() && bot.run();

    close(socketFd);
    return ok ? 0 : 1;
}
