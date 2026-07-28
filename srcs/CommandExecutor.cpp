#include "../inc/CommandExecutor.hpp"
#include "../inc/Client.hpp"
#include "../inc/Replies.hpp"

CommandExecutor::CommandExecutor(ClientMap &clients, ChannelMap &channels,
                                 const std::string &serverName,
                                 const std::string &serverPassword)
    : _clients(clients), _channels(channels), _serverName(serverName),
      _serverPassword(serverPassword)
{
}

void CommandExecutor::bindAll(IrcCommandDispatcher &dispatcher)
{
    dispatcher.bind("PASS", &CommandExecutor::pass);
    dispatcher.bind("NICK", &CommandExecutor::nick);
    dispatcher.bind("USER", &CommandExecutor::user);
    dispatcher.bind("QUIT", &CommandExecutor::quit);
    dispatcher.bind("JOIN", &CommandExecutor::join);
    dispatcher.bind("PART", &CommandExecutor::part);
    dispatcher.bind("TOPIC", &CommandExecutor::topic);
    dispatcher.bind("NAMES", &CommandExecutor::names);
    dispatcher.bind("PRIVMSG", &CommandExecutor::privmsg);
    dispatcher.bind("KICK", &CommandExecutor::kick);
    dispatcher.bind("INVITE", &CommandExecutor::invite);
    dispatcher.bind("MODE", &CommandExecutor::mode);
    dispatcher.bind("PING", &CommandExecutor::ping);
    dispatcher.bind("PONG", &CommandExecutor::pong);
    dispatcher.bind("CAP", &CommandExecutor::cap);
}

#define FORWARD(name) \
    void CommandExecutor::name(Client &client, const IrcMessage &message) \
    { cmd_##name(client, message.parameters, _clients, _channels, \
                 _serverName, _serverPassword); }

FORWARD(pass)
FORWARD(nick)
FORWARD(user)
FORWARD(quit)
FORWARD(join)
FORWARD(part)
FORWARD(topic)
FORWARD(names)
FORWARD(privmsg)
FORWARD(kick)
FORWARD(invite)
FORWARD(mode)

#undef FORWARD

void CommandExecutor::ping(Client &client, const IrcMessage &message)
{
    const std::string target = client.getNick().empty() ? "*" : client.getNick();

    if (message.parameters.empty() || message.parameters[0].empty())
        client.sendMsg(Reply::noOrigin(_serverName, target));
    else
        client.sendMsg(":" + _serverName + " PONG " + _serverName
                       + " :" + message.parameters[0]);
}

void CommandExecutor::pong(Client &, const IrcMessage &)
{
}

void CommandExecutor::cap(Client &client, const IrcMessage &message)
{
    const std::string target = client.getNick().empty() ? "*" : client.getNick();

    if (!message.parameters.empty() && message.parameters[0] == "LS")
        client.sendMsg(":" + _serverName + " CAP " + target + " LS :");
    else if (!message.parameters.empty() && message.parameters[0] == "REQ")
        client.sendMsg(":" + _serverName + " CAP " + target + " NAK :"
                       + (message.parameters.size() > 1
                          ? message.parameters[1] : ""));
}
