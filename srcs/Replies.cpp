#include "../inc/Replies.hpp"
#include <sstream>

namespace Reply
{

std::string make(const std::string &server,
                 const std::string &code,
                 const std::string &nick,
                 const std::string &body)
{
    return ":" + server + " " + code + " " + nick + " " + body;
}

/* ── Connection ──────────────────────────────────────────────────────── */

std::string welcome(const std::string &server, const std::string &nick, const std::string &prefix)
{
    return make(server, "001", nick, ":Welcome to the ft_irc Network " + prefix);
}

std::string yourHost(const std::string &server, const std::string &nick)
{
    return make(server, "002", nick, ":Your host is " + server + ", running ft_irc");
}

std::string created(const std::string &server, const std::string &nick)
{
    return make(server, "003", nick, ":This server was created today");
}

std::string myInfo(const std::string &server, const std::string &nick)
{
    return make(server, "004", nick, server + " ft_irc o itkol");
}

/* ── Channel info ────────────────────────────────────────────────────── */

std::string noTopic(const std::string &server, const std::string &nick, const std::string &chan)
{
    return make(server, "331", nick, chan + " :No topic is set");
}

std::string topic(const std::string &server, const std::string &nick,
                  const std::string &chan, const std::string &t)
{
    return make(server, "332", nick, chan + " :" + t);
}

std::string namReply(const std::string &server, const std::string &nick,
                     const std::string &chan, const std::string &names)
{
    return make(server, "353", nick, "= " + chan + " :" + names);
}

std::string endOfNames(const std::string &server, const std::string &nick, const std::string &chan)
{
    return make(server, "366", nick, chan + " :End of /NAMES list");
}

std::string inviting(const std::string &server, const std::string &nick,
                     const std::string &invited, const std::string &chan)
{
    return make(server, "341", nick, invited + " " + chan);
}

/* ── Errors ──────────────────────────────────────────────────────────── */

std::string noSuchNick(const std::string &server, const std::string &nick, const std::string &target)
{
    return make(server, "401", nick, target + " :No such nick/channel");
}

std::string noSuchChannel(const std::string &server, const std::string &nick, const std::string &chan)
{
    return make(server, "403", nick, chan + " :No such channel");
}

std::string cannotSendToChan(const std::string &server, const std::string &nick, const std::string &chan)
{
    return make(server, "404", nick, chan + " :Cannot send to channel");
}

std::string tooManyChannels(const std::string &server, const std::string &nick, const std::string &chan)
{
    return make(server, "405", nick, chan + " :You have joined too many channels");
}

std::string noRecipient(const std::string &server, const std::string &nick)
{
    return make(server, "411", nick, ":No recipient given");
}

std::string noTextToSend(const std::string &server, const std::string &nick)
{
    return make(server, "412", nick, ":No text to send");
}

std::string noOrigin(const std::string &server, const std::string &nick)
{
    return make(server, "409", nick, ":No origin specified");
}

std::string unknownCommand(const std::string &server, const std::string &nick, const std::string &cmd)
{
    return make(server, "421", nick, cmd + " :Unknown command");
}

std::string noMotd(const std::string &server, const std::string &nick)
{
    return make(server, "422", nick, ":MOTD File is missing");
}

std::string noNicknameGiven(const std::string &server, const std::string &nick)
{
    return make(server, "431", nick, ":No nickname given");
}

std::string erroneousNickname(const std::string &server, const std::string &nick,
                              const std::string &attempted)
{
    return make(server, "432", nick, attempted + " :Erroneous nickname");
}

std::string nicknameInUse(const std::string &server, const std::string &nick,
                          const std::string &attempted)
{
    return make(server, "433", nick, attempted + " :Nickname is already in use");
}

std::string notOnChannel(const std::string &server, const std::string &nick, const std::string &chan)
{
    return make(server, "442", nick, chan + " :You're not on that channel");
}

std::string userOnChannel(const std::string &server, const std::string &nick,
                          const std::string &target, const std::string &chan)
{
    return make(server, "443", nick, target + " " + chan + " :is already on channel");
}

std::string notRegistered(const std::string &server, const std::string &nick)
{
    return make(server, "451", nick, ":You have not registered");
}

std::string needMoreParams(const std::string &server, const std::string &nick, const std::string &cmd)
{
    return make(server, "461", nick, cmd + " :Not enough parameters");
}

std::string alreadyRegistered(const std::string &server, const std::string &nick)
{
    return make(server, "462", nick, ":You may not reregister");
}

std::string passwdMismatch(const std::string &server, const std::string &nick)
{
    return make(server, "464", nick, ":Password incorrect");
}

std::string channelIsFull(const std::string &server, const std::string &nick, const std::string &chan)
{
    return make(server, "471", nick, chan + " :Cannot join channel (+l)");
}

std::string inviteOnlyChan(const std::string &server, const std::string &nick, const std::string &chan)
{
    return make(server, "473", nick, chan + " :Cannot join channel (+i)");
}

std::string badChannelKey(const std::string &server, const std::string &nick, const std::string &chan)
{
    return make(server, "475", nick, chan + " :Cannot join channel (+k)");
}

std::string chanOpPrivsNeeded(const std::string &server, const std::string &nick, const std::string &chan)
{
    return make(server, "482", nick, chan + " :You're not channel operator");
}

std::string userNotInChannel(const std::string &server, const std::string &nick,
                              const std::string &target, const std::string &chan)
{
    return make(server, "441", nick, target + " " + chan + " :They aren't on that channel");
}

std::string unknownMode(const std::string &server, const std::string &nick, char modeChar)
{
    std::string m(1, modeChar);
    return make(server, "472", nick, m + " :is unknown mode char to me");
}

} // namespace Reply
