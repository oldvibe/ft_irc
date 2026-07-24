#ifndef COMMAND_EXECUTOR_HPP
#define COMMAND_EXECUTOR_HPP

#include "Commands.hpp"
#include "inc/command-dispatcher.hpp"

class CommandExecutor
{
public:
    CommandExecutor(ClientMap &clients, ChannelMap &channels,
                    const std::string &serverName,
                    const std::string &serverPassword);

    void bindAll(CommandDispatcher<CommandExecutor, Client> &dispatcher);

    void pass(Client &client, const IrcMessage &message);
    void nick(Client &client, const IrcMessage &message);
    void user(Client &client, const IrcMessage &message);
    void quit(Client &client, const IrcMessage &message);
    void join(Client &client, const IrcMessage &message);
    void part(Client &client, const IrcMessage &message);
    void topic(Client &client, const IrcMessage &message);
    void names(Client &client, const IrcMessage &message);
    void privmsg(Client &client, const IrcMessage &message);
    void kick(Client &client, const IrcMessage &message);
    void invite(Client &client, const IrcMessage &message);
    void mode(Client &client, const IrcMessage &message);
    void ping(Client &client, const IrcMessage &message);
    void pong(Client &client, const IrcMessage &message);
    void cap(Client &client, const IrcMessage &message);

private:
    ClientMap &_clients;
    ChannelMap &_channels;
    const std::string &_serverName;
    const std::string &_serverPassword;
};

typedef CommandDispatcher<CommandExecutor, Client> IrcCommandDispatcher;

#endif
