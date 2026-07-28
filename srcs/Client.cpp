#include "../inc/Client.hpp"
#include "../inc/Channel.hpp"

#include "../inc/ClientOutput.hpp"

#include <algorithm>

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

Client::Client(int fd, ClientOutput *output)
    : _fd(fd), _passOk(false), _hasNick(false), _hasUser(false),
      _isOperator(false), _welcomed(false), _disconnectRequested(false),
      _output(output)
{}

Client::~Client() {}

/* ── Getters ─────────────────────────────────────────────────────────── */

int         Client::getFd()       const { return _fd; }
std::string Client::getNick()     const { return _nick; }
std::string Client::getUser()     const { return _user; }
std::string Client::getRealname() const { return _realname; }
bool        Client::hasPassOk()   const { return _passOk; }
bool        Client::hasNick()     const { return _hasNick; }
bool        Client::hasUser()     const { return _hasUser; }
bool        Client::isOperator()  const { return _isOperator; }
bool        Client::hasWelcomed() const { return _welcomed; }
bool        Client::shouldDisconnect() const { return _disconnectRequested; }
const std::string &Client::getQuitReason() const { return _quitReason; }

bool Client::isRegistered() const
{
    return _passOk && _hasNick && _hasUser;
}

std::string Client::getPrefix() const
{
    // :nick!user@host
    return _nick + "!" + _user + "@" + (_hostname.empty() ? "localhost" : _hostname);
}

/* ── Setters ─────────────────────────────────────────────────────────── */

void Client::setNick(const std::string &nick)         { _nick = nick;   _hasNick = true; }
void Client::setUser(const std::string &user)         { _user = user;   _hasUser = true; }
void Client::setRealname(const std::string &realname) { _realname = realname; }
void Client::setHostname(const std::string &hostname) { _hostname = hostname; }
void Client::setPassOk(bool ok)                       { _passOk = ok; }
void Client::setOperator(bool op)                     { _isOperator = op; }

void Client::markWelcomed() { _welcomed = true; }

void Client::requestDisconnect(const std::string &reason)
{
    _disconnectRequested = true;
    _quitReason = reason;
}

/* ── Sending ─────────────────────────────────────────────────────────── */

void Client::sendMsg(const std::string &msg) const
{
    if (_output)
        _output->queueMessage(_fd, msg + "\r\n");
}

/* ── Channel membership ──────────────────────────────────────────────── */

void Client::joinChannel(Channel *ch)
{
    if (!isInChannel(ch->getName()))
        _channels.push_back(ch);
}

void Client::leaveChannel(Channel *ch)
{
    _channels.erase(
        std::remove(_channels.begin(), _channels.end(), ch),
        _channels.end());
}

bool Client::isInChannel(const std::string &name) const
{
    for (std::size_t i = 0; i < _channels.size(); ++i)
        if (ircNamesEqual(_channels[i]->getName(), name))
            return true;
    return false;
}

const std::vector<Channel *> &Client::getChannels() const
{
    return _channels;
}
