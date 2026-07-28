#include "../inc/Channel.hpp"
#include "../inc/Client.hpp"

#include <sstream>

namespace
{
char ircFoldChar(char value)
{
    if (value >= 'A' && value <= 'Z')
        return static_cast<char>(value - 'A' + 'a');
    if (value == '[') return '{';
    if (value == ']') return '}';
    if (value == '\\') return '|';
    if (value == '^') return '~';
    return value;
}

bool ircNamesEqual(const std::string &left, const std::string &right)
{
    if (left.size() != right.size())
        return false;
    for (std::string::size_type i = 0; i < left.size(); ++i)
    {
        if (ircFoldChar(left[i]) != ircFoldChar(right[i]))
            return false;
    }
    return true;
}
}

Channel::Channel(const std::string &name)
    : _name(name), _inviteOnly(false), _topicLocked(true),
      _hasKey(false), _hasLimit(false), _limit(0)
{}

Channel::~Channel() {}

/* ── Basic info ──────────────────────────────────────────────────────── */

const std::string &Channel::getName()  const { return _name; }
const std::string &Channel::getTopic() const { return _topic; }

void Channel::setTopic(const std::string &topic) { _topic = topic; }

/* ── Members ─────────────────────────────────────────────────────────── */

void Channel::addMember(Client *client)
{
    _members[client->getFd()] = client;
}

void Channel::removeMember(Client *client)
{
    _members.erase(client->getFd());
    _operators.erase(client->getFd());
    _invited.erase(client->getFd());
}

bool Channel::hasMember(int fd) const
{
    return _members.count(fd) > 0;
}

bool Channel::hasMember(const std::string &nick) const
{
    for (std::map<int, Client *>::const_iterator it = _members.begin();
         it != _members.end(); ++it)
        if (ircNamesEqual(it->second->getNick(), nick))
            return true;
    return false;
}

std::size_t Channel::memberCount() const { return _members.size(); }
bool   Channel::isEmpty()      const { return _members.empty(); }

const std::map<int, Client *> &Channel::getMembers() const { return _members; }

Client *Channel::getMemberByNick(const std::string &nick) const
{
    for (std::map<int, Client *>::const_iterator it = _members.begin();
         it != _members.end(); ++it)
        if (ircNamesEqual(it->second->getNick(), nick))
            return it->second;
    return NULL;
}

/* ── Operators ───────────────────────────────────────────────────────── */

void Channel::addOperator(int fd)    { _operators.insert(fd); }
void Channel::removeOperator(int fd) { _operators.erase(fd); }
bool Channel::isOperator(int fd) const { return _operators.count(fd) > 0; }

/* ── Invite list ─────────────────────────────────────────────────────── */

void Channel::addInvited(int fd)       { _invited.insert(fd); }
void Channel::removeInvited(int fd)    { _invited.erase(fd); }
bool Channel::isInvited(int fd) const  { return _invited.count(fd) > 0; }

/* ── Modes ───────────────────────────────────────────────────────────── */

bool        Channel::isInviteOnly()  const { return _inviteOnly; }
bool        Channel::isTopicLocked() const { return _topicLocked; }
bool        Channel::hasKey()        const { return _hasKey; }
bool        Channel::hasLimit()      const { return _hasLimit; }
std::string Channel::getKey()        const { return _key; }
std::size_t Channel::getLimit()      const { return _limit; }

void Channel::setInviteOnly(bool v)          { _inviteOnly   = v; }
void Channel::setTopicLocked(bool v)         { _topicLocked  = v; }
void Channel::setKey(const std::string &k)   { _key = k; _hasKey = true; }
void Channel::unsetKey()                     { _key.clear(); _hasKey = false; }
void Channel::setLimit(std::size_t l)        { _limit = l; _hasLimit = true; }
void Channel::unsetLimit()                   { _limit = 0; _hasLimit = false; }

std::string Channel::getModeString() const
{
    std::string modes = "+";
    std::string params;

    if (_inviteOnly)  modes += 'i';
    if (_topicLocked) modes += 't';
    if (_hasKey)      { modes += 'k'; params += " *"; }
    if (_hasLimit)    {
        modes += 'l';
        std::ostringstream oss;
        oss << _limit;
        params += " " + oss.str();
    }
    if (modes == "+") return "";
    return modes + params;
}

/* ── Broadcast ───────────────────────────────────────────────────────── */

void Channel::broadcast(const std::string &msg, int skipFd) const
{
    for (std::map<int, Client *>::const_iterator it = _members.begin();
         it != _members.end(); ++it)
    {
        if (it->first != skipFd)
            it->second->sendMsg(msg);
    }
}
