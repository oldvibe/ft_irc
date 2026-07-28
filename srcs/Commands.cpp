#include "../inc/Commands.hpp"
#include "../inc/Client.hpp"
#include "../inc/Channel.hpp"
#include "../inc/Replies.hpp"
#include <sstream>
#include <algorithm>
#include <cctype>
#include <limits>
#include <set>

// ─────────────────────────────────────────────────────────────────────
// Internal helpers
// ─────────────────────────────────────────────────────────────────────

static char ircFoldChar(char value)
{
    if (value >= 'A' && value <= 'Z')
        return static_cast<char>(value - 'A' + 'a');
    if (value == '[') return '{';
    if (value == ']') return '}';
    if (value == '\\') return '|';
    if (value == '^') return '~';
    return value;
}

static std::string ircFold(const std::string &value)
{
    std::string folded(value);

    for (std::string::size_type i = 0; i < folded.size(); ++i)
        folded[i] = ircFoldChar(folded[i]);
    return folded;
}

static bool ircNamesEqual(const std::string &left, const std::string &right)
{
    return ircFold(left) == ircFold(right);
}

static std::string replyTarget(const Client &client)
{
    return client.getNick().empty() ? "*" : client.getNick();
}

static bool isNickSpecial(char value)
{
    const std::string special("[]\\`_^{|}");
    return special.find(value) != std::string::npos;
}

static bool isValidNick(const std::string &nick)
{
    if (nick.empty() || nick.size() > 9)
        return false;
    if (!std::isalpha(static_cast<unsigned char>(nick[0]))
        && !isNickSpecial(nick[0]))
        return false;
    for (std::string::size_type i = 1; i < nick.size(); ++i)
    {
        if (!std::isalnum(static_cast<unsigned char>(nick[i]))
            && !isNickSpecial(nick[i]) && nick[i] != '-')
            return false;
    }
    return true;
}

static bool isValidChannelName(const std::string &name)
{
    if (name.size() < 2 || name.size() > 50 || name[0] != '#')
        return false;
    for (std::string::size_type i = 1; i < name.size(); ++i)
    {
        const unsigned char value = static_cast<unsigned char>(name[i]);
        if (value == 7 || value == ' ' || value == ',' || value == ':')
            return false;
    }
    return true;
}

static bool nickInUse(const std::string &nick, const ClientMap &clients, int excludeFd)
{
    for (ClientMap::const_iterator it = clients.begin(); it != clients.end(); ++it)
        if (it->first != excludeFd
            && ircNamesEqual(it->second->getNick(), nick))
            return true;
    return false;
}

static Client *findClientByNick(const std::string &nick, const ClientMap &clients)
{
    for (ClientMap::const_iterator it = clients.begin(); it != clients.end(); ++it)
        if (ircNamesEqual(it->second->getNick(), nick))
            return it->second;
    return NULL;
}

static ChannelMap::iterator findChannel(ChannelMap &channels,
                                        const std::string &name)
{
    ChannelMap::iterator found = channels.find(ircFold(name));
    if (found != channels.end())
        return found;
    for (found = channels.begin(); found != channels.end(); ++found)
    {
        if (ircNamesEqual(found->second->getName(), name))
            return found;
    }
    return channels.end();
}

static bool parsePositiveLimit(const std::string &text, std::size_t &limit)
{
    if (text.empty())
        return false;
    limit = 0;
    for (std::string::size_type i = 0; i < text.size(); ++i)
    {
        if (text[i] < '0' || text[i] > '9')
            return false;
        const std::size_t digit = static_cast<std::size_t>(text[i] - '0');
        if (limit > (std::numeric_limits<std::size_t>::max() - digit) / 10)
            return false;
        limit = limit * 10 + digit;
    }
    return limit != 0;
}

static void appendAppliedMode(std::string &modes, bool adding, char mode,
                              bool &hasDirection, bool &lastAdding)
{
    if (!hasDirection || lastAdding != adding)
    {
        modes += adding ? '+' : '-';
        hasDirection = true;
        lastAdding = adding;
    }
    modes += mode;
}

// Build NAMES list for a channel (prefix @ for ops)
static std::string buildNamesList(const Channel &ch)
{
    std::string names;
    const std::map<int, Client *> &members = ch.getMembers();
    for (std::map<int, Client *>::const_iterator it = members.begin(); it != members.end(); ++it)
    {
        if (!names.empty()) names += ' ';
        if (ch.isOperator(it->first)) names += '@';
        names += it->second->getNick();
    }
    return names;
}

// Send registration burst (001-004 + MOTD placeholder)
static void maybeSendWelcome(Client &client, const std::string &server)
{
    if (!client.isRegistered() || client.hasWelcomed())
        return;
    client.markWelcomed();
    client.sendMsg(Reply::welcome(server, client.getNick(), client.getPrefix()));
    client.sendMsg(Reply::yourHost(server, client.getNick()));
    client.sendMsg(Reply::created(server, client.getNick()));
    client.sendMsg(Reply::myInfo(server, client.getNick()));
    client.sendMsg(Reply::noMotd(server, client.getNick()));
}

// ─────────────────────────────────────────────────────────────────────
// PASS
// ─────────────────────────────────────────────────────────────────────
void cmd_pass(Client &client, const std::vector<std::string> &args,
              ClientMap &, ChannelMap &,
              const std::string &server, const std::string &password)
{
    if (client.isRegistered()) {
        client.sendMsg(Reply::alreadyRegistered(server, client.getNick()));
        return;
    }
    if (args.empty() || args[0].empty()) {
        client.sendMsg(Reply::needMoreParams(server, replyTarget(client), "PASS"));
        return;
    }
    client.setPassOk(args[0] == password);
    if (!client.hasPassOk())
        client.sendMsg(Reply::passwdMismatch(server, replyTarget(client)));
    else
        maybeSendWelcome(client, server);
}

// ─────────────────────────────────────────────────────────────────────
// NICK
// ─────────────────────────────────────────────────────────────────────
void cmd_nick(Client &client, const std::vector<std::string> &args,
              ClientMap &clients, ChannelMap &,
              const std::string &server, const std::string &)
{
    if (!client.hasPassOk()) {
        client.sendMsg(Reply::passwdMismatch(server, replyTarget(client)));
        return;
    }
    if (args.empty() || args[0].empty()) {
        client.sendMsg(Reply::noNicknameGiven(server, replyTarget(client)));
        return;
    }
    const std::string &newNick = args[0];
    if (!isValidNick(newNick)) {
        client.sendMsg(Reply::erroneousNickname(server, replyTarget(client), newNick));
        return;
    }
    if (nickInUse(newNick, clients, client.getFd())) {
        client.sendMsg(Reply::nicknameInUse(server, replyTarget(client), newNick));
        return;
    }
    // Notify channels of nick change
    if (client.isRegistered()) {
        const std::string msg = ":" + client.getPrefix() + " NICK :" + newNick;
        const std::vector<Channel *> &chans = client.getChannels();
        std::set<int> recipients;
        recipients.insert(client.getFd());
        for (std::size_t i = 0; i < chans.size(); ++i)
        {
            const std::map<int, Client *> &members = chans[i]->getMembers();
            for (std::map<int, Client *>::const_iterator it = members.begin();
                 it != members.end(); ++it)
                recipients.insert(it->first);
        }
        for (std::set<int>::const_iterator fd = recipients.begin();
             fd != recipients.end(); ++fd)
        {
            ClientMap::iterator recipient = clients.find(*fd);
            if (recipient != clients.end())
                recipient->second->sendMsg(msg);
        }
    }
    client.setNick(newNick);
    maybeSendWelcome(client, server);
}

// ─────────────────────────────────────────────────────────────────────
// USER
// ─────────────────────────────────────────────────────────────────────
void cmd_user(Client &client, const std::vector<std::string> &args,
              ClientMap &, ChannelMap &,
              const std::string &server, const std::string &)
{
    if (client.hasUser()) {
        client.sendMsg(Reply::alreadyRegistered(server, client.getNick()));
        return;
    }
    if (!client.hasPassOk()) {
        client.sendMsg(Reply::passwdMismatch(server, replyTarget(client)));
        return;
    }
    // USER <username> <hostname> <servername> :<realname>
    if (args.size() < 4 || args[0].empty()) {
        client.sendMsg(Reply::needMoreParams(server, replyTarget(client), "USER"));
        return;
    }
    client.setUser(args[0]);
    client.setRealname(args[3]);

    maybeSendWelcome(client, server);
}

// ─────────────────────────────────────────────────────────────────────
// QUIT
// ─────────────────────────────────────────────────────────────────────
void cmd_quit(Client &client, const std::vector<std::string> &args,
              ClientMap &, ChannelMap &channels,
              const std::string &, const std::string &)
{
    const std::string reason = (args.empty() || args[0].empty())
        ? "Client quit" : args[0];
    client.requestDisconnect(reason);
    (void)channels;
}

// ─────────────────────────────────────────────────────────────────────
// JOIN
// ─────────────────────────────────────────────────────────────────────
void cmd_join(Client &client, const std::vector<std::string> &args,
              ClientMap &, ChannelMap &channels,
              const std::string &server, const std::string &)
{
    if (!client.isRegistered()) {
        client.sendMsg(Reply::notRegistered(server, replyTarget(client)));
        return;
    }
    if (args.empty() || args[0].empty()) {
        client.sendMsg(Reply::needMoreParams(server, replyTarget(client), "JOIN"));
        return;
    }
    // JOIN supports comma-separated channel lists: JOIN #a,#b key1,key2
    // Split channel names and keys
    std::vector<std::string> chanNames, keys;
    {
        std::istringstream ss(args[0]);
        std::string tok;
        while (std::getline(ss, tok, ',')) chanNames.push_back(tok);
    }
    if (args.size() > 1) {
        std::istringstream ss(args[1]);
        std::string tok;
        while (std::getline(ss, tok, ',')) keys.push_back(tok);
    }

    for (size_t i = 0; i < chanNames.size(); ++i)
    {
        const std::string &requestedName = chanNames[i];
        const std::string key = (i < keys.size()) ? keys[i] : "";

        if (!isValidChannelName(requestedName)) {
            client.sendMsg(Reply::noSuchChannel(server, client.getNick(), requestedName));
            continue;
        }

        // Create if needed
        Channel *chan = NULL;
        const std::string mapKey = ircFold(requestedName);
        ChannelMap::iterator it = findChannel(channels, requestedName);
        if (it == channels.end()) {
            chan = new Channel(requestedName);
            channels[mapKey] = chan;
        } else {
            chan = it->second;
        }
        const std::string &chanName = chan->getName();

        // Already in channel
        if (chan->hasMember(client.getFd()))
            continue;

        // Mode checks
        if (chan->isInviteOnly() && !chan->isInvited(client.getFd())) {
            client.sendMsg(Reply::inviteOnlyChan(server, client.getNick(), chanName));
            continue;
        }
        if (chan->hasKey() && chan->getKey() != key) {
            client.sendMsg(Reply::badChannelKey(server, client.getNick(), chanName));
            continue;
        }
        if (chan->hasLimit() && chan->memberCount() >= chan->getLimit()) {
            client.sendMsg(Reply::channelIsFull(server, client.getNick(), chanName));
            continue;
        }

        chan->addMember(&client);
        client.joinChannel(chan);
        chan->removeInvited(client.getFd());

        // First member becomes operator
        if (chan->memberCount() == 1)
            chan->addOperator(client.getFd());

        // Notify channel
        std::string joinMsg = ":" + client.getPrefix() + " JOIN :" + chanName;
        chan->broadcast(joinMsg, -1);

        // Send topic
        if (chan->getTopic().empty())
            client.sendMsg(Reply::noTopic(server, client.getNick(), chanName));
        else
            client.sendMsg(Reply::topic(server, client.getNick(), chanName, chan->getTopic()));

        // Send NAMES
        client.sendMsg(Reply::namReply(server, client.getNick(), chanName, buildNamesList(*chan)));
        client.sendMsg(Reply::endOfNames(server, client.getNick(), chanName));
    }
}

// ─────────────────────────────────────────────────────────────────────
// PART
// ─────────────────────────────────────────────────────────────────────
void cmd_part(Client &client, const std::vector<std::string> &args,
              ClientMap &, ChannelMap &channels,
              const std::string &server, const std::string &)
{
    if (!client.isRegistered()) {
        client.sendMsg(Reply::notRegistered(server, replyTarget(client)));
        return;
    }
    if (args.empty() || args[0].empty()) {
        client.sendMsg(Reply::needMoreParams(server, replyTarget(client), "PART"));
        return;
    }

    ChannelMap::iterator it = findChannel(channels, args[0]);
    if (it == channels.end()) {
        client.sendMsg(Reply::noSuchChannel(server, client.getNick(), args[0]));
        return;
    }
    Channel *chan = it->second;
    const std::string &chanName = chan->getName();
    if (!chan->hasMember(client.getFd())) {
        client.sendMsg(Reply::notOnChannel(server, client.getNick(), chanName));
        return;
    }
    const std::string reason = (args.size() > 1) ? args[1] : client.getNick();
    const std::string partMsg = ":" + client.getPrefix() + " PART "
        + chanName + " :" + reason;
    chan->broadcast(partMsg, -1);
    chan->removeMember(&client);
    client.leaveChannel(chan);

    if (chan->isEmpty()) {
        channels.erase(it);
        delete chan;
    }
}

// ─────────────────────────────────────────────────────────────────────
// TOPIC
// ─────────────────────────────────────────────────────────────────────
void cmd_topic(Client &client, const std::vector<std::string> &args,
               ClientMap &, ChannelMap &channels,
               const std::string &server, const std::string &)
{
    if (!client.isRegistered()) {
        client.sendMsg(Reply::notRegistered(server, replyTarget(client)));
        return;
    }
    if (args.empty() || args[0].empty()) {
        client.sendMsg(Reply::needMoreParams(server, replyTarget(client), "TOPIC"));
        return;
    }
    ChannelMap::iterator it = findChannel(channels, args[0]);
    if (it == channels.end()) {
        client.sendMsg(Reply::noSuchChannel(server, client.getNick(), args[0]));
        return;
    }
    Channel *chan = it->second;
    const std::string &chanName = chan->getName();
    if (!chan->hasMember(client.getFd())) {
        client.sendMsg(Reply::notOnChannel(server, client.getNick(), chanName));
        return;
    }

    // Query
    if (args.size() == 1) {
        if (chan->getTopic().empty())
            client.sendMsg(Reply::noTopic(server, client.getNick(), chanName));
        else
            client.sendMsg(Reply::topic(server, client.getNick(), chanName, chan->getTopic()));
        return;
    }

    // Set
    if (chan->isTopicLocked() && !chan->isOperator(client.getFd())) {
        client.sendMsg(Reply::chanOpPrivsNeeded(server, client.getNick(), chanName));
        return;
    }
    chan->setTopic(args[1]);
    const std::string msg = ":" + client.getPrefix() + " TOPIC "
        + chanName + " :" + args[1];
    chan->broadcast(msg, -1);
}

// ─────────────────────────────────────────────────────────────────────
// NAMES
// ─────────────────────────────────────────────────────────────────────
void cmd_names(Client &client, const std::vector<std::string> &args,
               ClientMap &, ChannelMap &channels,
               const std::string &server, const std::string &)
{
    if (!client.isRegistered()) {
        client.sendMsg(Reply::notRegistered(server, replyTarget(client)));
        return;
    }
    if (args.empty() || args[0].empty()) {
        if (channels.empty())
            client.sendMsg(Reply::endOfNames(server, client.getNick(), "*"));
        for (ChannelMap::const_iterator channel = channels.begin();
             channel != channels.end(); ++channel)
        {
            const std::string &name = channel->second->getName();
            client.sendMsg(Reply::namReply(server, client.getNick(), name,
                                           buildNamesList(*channel->second)));
            client.sendMsg(Reply::endOfNames(server, client.getNick(), name));
        }
        return;
    }

    ChannelMap::iterator it = findChannel(channels, args[0]);
    if (it == channels.end()) {
        client.sendMsg(Reply::endOfNames(server, client.getNick(), args[0]));
        return;
    }
    const std::string &chanName = it->second->getName();
    client.sendMsg(Reply::namReply(server, client.getNick(), chanName,
                                   buildNamesList(*it->second)));
    client.sendMsg(Reply::endOfNames(server, client.getNick(), chanName));
}

// ─────────────────────────────────────────────────────────────────────
// PRIVMSG
// ─────────────────────────────────────────────────────────────────────
void cmd_privmsg(Client &client, const std::vector<std::string> &args,
                 ClientMap &clients, ChannelMap &channels,
                 const std::string &server, const std::string &)
{
    if (!client.isRegistered()) {
        client.sendMsg(Reply::notRegistered(server, replyTarget(client)));
        return;
    }
    if (args.empty() || args[0].empty()) {
        client.sendMsg(Reply::noRecipient(server, client.getNick()));
        return;
    }
    if (args.size() < 2 || args[1].empty()) {
        client.sendMsg(Reply::noTextToSend(server, client.getNick()));
        return;
    }
    const std::string &target = args[0];
    const std::string &text   = args[1];
    std::string msg = ":" + client.getPrefix() + " PRIVMSG " + target + " :" + text;

    if (target[0] == '#') {
        ChannelMap::iterator it = findChannel(channels, target);
        if (it == channels.end()) {
            client.sendMsg(Reply::noSuchChannel(server, client.getNick(), target));
            return;
        }
        if (!it->second->hasMember(client.getFd())) {
            client.sendMsg(Reply::cannotSendToChan(server, client.getNick(), target));
            return;
        }
        msg = ":" + client.getPrefix() + " PRIVMSG "
            + it->second->getName() + " :" + text;
        it->second->broadcast(msg, client.getFd());
    } else {
        Client *dest = findClientByNick(target, clients);
        if (!dest) {
            client.sendMsg(Reply::noSuchNick(server, client.getNick(), target));
            return;
        }
        dest->sendMsg(msg);
    }
}

// ─────────────────────────────────────────────────────────────────────
// KICK
// ─────────────────────────────────────────────────────────────────────
void cmd_kick(Client &client, const std::vector<std::string> &args,
              ClientMap &, ChannelMap &channels,
              const std::string &server, const std::string &)
{
    if (!client.isRegistered()) {
        client.sendMsg(Reply::notRegistered(server, replyTarget(client)));
        return;
    }
    // KICK #channel nick [:reason]
    if (args.size() < 2 || args[0].empty() || args[1].empty()) {
        client.sendMsg(Reply::needMoreParams(server, client.getNick(), "KICK"));
        return;
    }
    ChannelMap::iterator it = findChannel(channels, args[0]);
    if (it == channels.end()) {
        client.sendMsg(Reply::noSuchChannel(server, client.getNick(), args[0]));
        return;
    }
    Channel *chan = it->second;
    const std::string &chanName = chan->getName();
    if (!chan->hasMember(client.getFd())) {
        client.sendMsg(Reply::notOnChannel(server, client.getNick(), chanName));
        return;
    }
    if (!chan->isOperator(client.getFd())) {
        client.sendMsg(Reply::chanOpPrivsNeeded(server, client.getNick(), chanName));
        return;
    }
    Client *target = chan->getMemberByNick(args[1]);
    if (!target) {
        client.sendMsg(Reply::userNotInChannel(server, client.getNick(), args[1], chanName));
        return;
    }
    std::string reason = (args.size() > 2) ? args[2] : client.getNick();
    const std::string msg = ":" + client.getPrefix() + " KICK " + chanName
        + " " + target->getNick() + " :" + reason;
    chan->broadcast(msg, -1);

    chan->removeMember(target);
    target->leaveChannel(chan);

    if (chan->isEmpty()) {
        channels.erase(it);
        delete chan;
    }
}

// ─────────────────────────────────────────────────────────────────────
// INVITE
// ─────────────────────────────────────────────────────────────────────
void cmd_invite(Client &client, const std::vector<std::string> &args,
                ClientMap &clients, ChannelMap &channels,
                const std::string &server, const std::string &)
{
    if (!client.isRegistered()) {
        client.sendMsg(Reply::notRegistered(server, replyTarget(client)));
        return;
    }
    if (args.size() < 2 || args[0].empty() || args[1].empty()) {
        client.sendMsg(Reply::needMoreParams(server, client.getNick(), "INVITE"));
        return;
    }
    ChannelMap::iterator chanIt = findChannel(channels, args[1]);
    if (chanIt == channels.end()) {
        client.sendMsg(Reply::noSuchChannel(server, client.getNick(), args[1]));
        return;
    }
    Channel *chan = chanIt->second;
    const std::string &chanName = chan->getName();
    if (!chan->hasMember(client.getFd())) {
        client.sendMsg(Reply::notOnChannel(server, client.getNick(), chanName));
        return;
    }
    if (!chan->isOperator(client.getFd())) {
        client.sendMsg(Reply::chanOpPrivsNeeded(server, client.getNick(), chanName));
        return;
    }
    Client *target = findClientByNick(args[0], clients);
    if (!target) {
        client.sendMsg(Reply::noSuchNick(server, client.getNick(), args[0]));
        return;
    }
    if (chan->hasMember(target->getFd())) {
        client.sendMsg(Reply::userOnChannel(server, client.getNick(),
                                            target->getNick(), chanName));
        return;
    }
    chan->addInvited(target->getFd());
    client.sendMsg(Reply::inviting(server, client.getNick(),
                                   target->getNick(), chanName));
    target->sendMsg(":" + client.getPrefix() + " INVITE "
                    + target->getNick() + " :" + chanName);
}

// ─────────────────────────────────────────────────────────────────────
// MODE
// ─────────────────────────────────────────────────────────────────────
// Supports channel modes: +/-  i  t  k  o  l
void cmd_mode(Client &client, const std::vector<std::string> &args,
              ClientMap &clients, ChannelMap &channels,
              const std::string &server, const std::string &)
{
    if (!client.isRegistered()) {
        client.sendMsg(Reply::notRegistered(server, replyTarget(client)));
        return;
    }
    if (args.empty() || args[0].empty()) {
        client.sendMsg(Reply::needMoreParams(server, replyTarget(client), "MODE"));
        return;
    }

    // MODE #chan (query current modes)
    ChannelMap::iterator chanIt = findChannel(channels, args[0]);
    if (chanIt == channels.end()) {
        client.sendMsg(Reply::noSuchChannel(server, client.getNick(), args[0]));
        return;
    }
    Channel *chan = chanIt->second;
    const std::string &chanName = chan->getName();

    if (args.size() == 1) {
        const std::string currentModes = chan->getModeString();
        client.sendMsg(":" + server + " 324 " + client.getNick() + " "
                       + chanName + " " + currentModes);
        return;
    }
    if (args[1].empty()) {
        client.sendMsg(Reply::needMoreParams(server, client.getNick(), "MODE"));
        return;
    }

    if (!chan->hasMember(client.getFd())) {
        client.sendMsg(Reply::notOnChannel(server, client.getNick(), chanName));
        return;
    }
    if (!chan->isOperator(client.getFd())) {
        client.sendMsg(Reply::chanOpPrivsNeeded(server, client.getNick(), chanName));
        return;
    }

    const std::string &modeStr = args[1];
    bool adding = true;
    bool hasDirection = false;
    std::size_t paramIdx = 2;
    std::string appliedModes;
    std::string appliedParams;
    bool hasAppliedDirection = false;
    bool lastAppliedAdding = true;

    for (std::string::size_type i = 0; i < modeStr.size(); ++i)
    {
        const char mode = modeStr[i];
        if (mode == '+' || mode == '-')
        {
            adding = mode == '+';
            hasDirection = true;
            continue;
        }
        if (!hasDirection)
        {
            client.sendMsg(Reply::unknownMode(server, client.getNick(), mode));
            continue;
        }

        switch (mode)
        {
            case 'i':
                chan->setInviteOnly(adding);
                appendAppliedMode(appliedModes, adding, mode,
                                  hasAppliedDirection, lastAppliedAdding);
                break;

            case 't':
                chan->setTopicLocked(adding);
                appendAppliedMode(appliedModes, adding, mode,
                                  hasAppliedDirection, lastAppliedAdding);
                break;

            case 'k':
                if (adding)
                {
                    if (paramIdx >= args.size() || args[paramIdx].empty()) {
                        client.sendMsg(Reply::needMoreParams(server, client.getNick(), "MODE +k"));
                        if (paramIdx < args.size()) ++paramIdx;
                        break;
                    }
                    const std::string key = args[paramIdx++];
                    chan->setKey(key);
                    appendAppliedMode(appliedModes, adding, mode,
                                      hasAppliedDirection, lastAppliedAdding);
                    appliedParams += " " + key;
                }
                else
                {
                    chan->unsetKey();
                    appendAppliedMode(appliedModes, adding, mode,
                                      hasAppliedDirection, lastAppliedAdding);
                }
                break;

            case 'o':
                if (paramIdx >= args.size() || args[paramIdx].empty()) {
                    client.sendMsg(Reply::needMoreParams(server, client.getNick(), "MODE +/-o"));
                    if (paramIdx < args.size()) ++paramIdx;
                    break;
                }
                {
                    const std::string requestedNick = args[paramIdx++];
                    Client *target = chan->getMemberByNick(requestedNick);
                    if (!target) {
                        client.sendMsg(Reply::userNotInChannel(server,
                            client.getNick(), requestedNick, chanName));
                        break;
                    }
                    if (adding) chan->addOperator(target->getFd());
                    else        chan->removeOperator(target->getFd());
                    appendAppliedMode(appliedModes, adding, mode,
                                      hasAppliedDirection, lastAppliedAdding);
                    appliedParams += " " + target->getNick();
                }
                break;

            case 'l':
                if (adding)
                {
                    if (paramIdx >= args.size() || args[paramIdx].empty()) {
                        client.sendMsg(Reply::needMoreParams(server, client.getNick(), "MODE +l"));
                        if (paramIdx < args.size()) ++paramIdx;
                        break;
                    }
                    const std::string requestedLimit = args[paramIdx++];
                    std::size_t limit = 0;
                    if (!parsePositiveLimit(requestedLimit, limit)) {
                        client.sendMsg(Reply::needMoreParams(server,
                                                             client.getNick(),
                                                             "MODE +l"));
                        break;
                    }
                    chan->setLimit(limit);
                    appendAppliedMode(appliedModes, adding, mode,
                                      hasAppliedDirection, lastAppliedAdding);
                    appliedParams += " " + requestedLimit;
                }
                else
                {
                    chan->unsetLimit();
                    appendAppliedMode(appliedModes, adding, mode,
                                      hasAppliedDirection, lastAppliedAdding);
                }
                break;

            default:
                client.sendMsg(Reply::unknownMode(server, client.getNick(), mode));
                break;
        }
    }

    if (!appliedModes.empty())
    {
        const std::string modeMsg = ":" + client.getPrefix() + " MODE "
            + chanName + " " + appliedModes + appliedParams;
        chan->broadcast(modeMsg, -1);
    }
    (void)clients;
}
