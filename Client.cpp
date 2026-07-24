#include "Client.hpp"
#include "Channel.hpp"
#include <sys/socket.h>
#include <algorithm>

Client::Client(int fd)
    : _fd(fd), _passOk(false), _hasNick(false), _hasUser(false), _isOperator(false)
{}

Client::~Client() {}

/* ── Getters ─────────────────────────────────────────────────────────── */

int         Client::getFd()       const { return _fd; }
std::string Client::getNick()     const { return _nick; }
std::string Client::getUser()     const { return _user; }
std::string Client::getRealname() const { return _realname; }
std::string Client::getBuffer()   const { return _recvBuf; }
bool        Client::hasPassOk()   const { return _passOk; }
bool        Client::hasNick()     const { return _hasNick; }
bool        Client::hasUser()     const { return _hasUser; }
bool        Client::isOperator()  const { return _isOperator; }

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

/* ── Buffer management ───────────────────────────────────────────────── */

void Client::appendToBuffer(const std::string &data)
{
    _recvBuf += data;
}

void Client::clearBuffer()
{
    _recvBuf.clear();
}

bool Client::hasCompleteLine() const
{
    return _recvBuf.find('\n') != std::string::npos;
}

// Extracts one complete line (strips trailing \r\n).
// Call in a loop while hasCompleteLine() is true.
std::string Client::extractLine()
{
    size_t pos = _recvBuf.find('\n');
    if (pos == std::string::npos)
        return "";

    std::string line = _recvBuf.substr(0, pos);
    _recvBuf.erase(0, pos + 1);

    // strip trailing \r
    if (!line.empty() && line[line.size() - 1] == '\r')
        line.erase(line.size() - 1);

    return line;
}

/* ── Sending ─────────────────────────────────────────────────────────── */

void Client::sendMsg(const std::string &msg) const
{
    std::string full = msg + "\r\n";
    send_response(_fd, full.c_str(), full.size());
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
    for (size_t i = 0; i < _channels.size(); ++i)
        if (_channels[i]->getName() == name)
            return true;
    return false;
}

const std::vector<Channel *> &Client::getChannels() const
{
    return _channels;
}
