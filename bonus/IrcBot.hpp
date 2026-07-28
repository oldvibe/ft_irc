#ifndef IRC_BOT_HPP
#define IRC_BOT_HPP

#include <string>

class IrcBot
{
public:
    IrcBot(int socketFd, const std::string &password,
           const std::string &channel, const std::string &nick);

    static int connectToServer(const std::string &host, unsigned short port);
    bool registerWithServer();
    bool run();

private:
    static std::string numberToString(unsigned int value);
    static bool sendLine(int socketFd, const std::string &line);

    bool processPending();
    bool handleLine(const std::string &line);
    bool handleCommand(const std::string &line);
    bool say(const std::string &message);

    int _socketFd;
    std::string _password;
    std::string _channel;
    std::string _nick;
    std::string _pending;
    bool _joined;
};

#endif
