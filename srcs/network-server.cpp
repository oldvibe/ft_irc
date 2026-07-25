#include "../inc/network-server.hpp"
#include "../Client.hpp"
#include "../Channel.hpp"
#include "../Replies.hpp"

#include <arpa/inet.h>
#include <csignal>
#include <fcntl.h>
#include <set>

volatile sig_atomic_t NetworkServer::_stopRequested = 0;

void NetworkServer::handleStopSignal(int)
{
    _stopRequested = 1;
}

void NetworkServer::parseInput(char **argv)
{
    char *end = NULL;

    errno = 0;
    const long value = std::strtol(argv[1], &end, 10);
    if (errno == ERANGE || end == argv[1] || *end != '\0'
        || value < 1 || value > 65535)
        throw PortInputException();
    _port = static_cast<int>(value);
    _password = argv[2];
    if (_password.empty())
        throw PasswordInputException();
}

void NetworkServer::setServerAddress(void)
{
    std::memset(&_serverAddress, 0, sizeof(_serverAddress));
    _serverAddress.sin_family = AF_INET;
    _serverAddress.sin_port = htons(_port);
    _serverAddress.sin_addr.s_addr = htonl(INADDR_ANY);
    _serverAddressLength = sizeof(_serverAddress);
}

void NetworkServer::createServerSocket(void)
{
    _listenFd = socket(AF_INET, SOCK_STREAM, 0);
    if (_listenFd == -1)
        throw ServerException("ERROR: socket() failed: " + std::string(std::strerror(errno)));

    int enabled = 1;
    if (setsockopt(_listenFd, SOL_SOCKET, SO_REUSEADDR,
                   &enabled, sizeof(enabled)) == -1)
        throw ServerException("ERROR: setsockopt() failed: " + std::string(std::strerror(errno)));

    if (fcntl(_listenFd, F_SETFL, O_NONBLOCK) == -1)
        throw ServerException("ERROR: fcntl() failed: " + std::string(std::strerror(errno)));

    setServerAddress();
    if (bind(_listenFd, reinterpret_cast<struct sockaddr *>(&_serverAddress),
             _serverAddressLength) == -1)
        throw ServerException("ERROR: bind() failed: " + std::string(std::strerror(errno)));
    if (listen(_listenFd, BACKLOG) == -1)
        throw ServerException("ERROR: listen() failed: " + std::string(std::strerror(errno)));

    std::memset(_pollFds, 0, sizeof(_pollFds));
    _pollFds[0].fd = _listenFd;
    _pollFds[0].events = POLLIN;
    _pollCount = 1;
}

void NetworkServer::acceptClients(void)
{
    while (true)
    {
        struct sockaddr_in peer;
        socklen_t peerLength = sizeof(peer);
        const int clientFd = accept(_listenFd,
            reinterpret_cast<struct sockaddr *>(&peer), &peerLength);

        if (clientFd == -1)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                return;
            if (errno == EINTR || errno == ECONNABORTED
#ifdef EPROTO
                || errno == EPROTO
#endif
            )
                continue;
            throw ServerException("ERROR: accept() failed: " + std::string(std::strerror(errno)));
        }
        if (_pollCount >= MAX_POLL_FDS)
        {
            close(clientFd);
            continue;
        }

        if (fcntl(clientFd, F_SETFL, O_NONBLOCK) == -1)
        {
            close(clientFd);
            continue;
        }

        Client *client = NULL;
        bool clientInserted = false;
        try
        {
            client = new Client(clientFd, this);
            const char *address = inet_ntoa(peer.sin_addr);
            const std::string hostname = address ? address : "unknown";
            client->setHostname(hostname);
            if (!_clients.insert(std::make_pair(clientFd, client)).second)
                throw ServerException("ERROR: duplicate client descriptor");
            clientInserted = true;
            if (!_peerAddresses.insert(std::make_pair(clientFd, hostname)).second)
                throw ServerException("ERROR: duplicate peer descriptor");
        }
        catch (...)
        {
            if (clientInserted)
                _clients.erase(clientFd);
            _peerAddresses.erase(clientFd);
            delete client;
            close(clientFd);
            throw;
        }

        _pollFds[_pollCount].fd = clientFd;
        _pollFds[_pollCount].events = POLLIN;
        _pollFds[_pollCount].revents = 0;
        ++_pollCount;
    }
}

std::string NetworkServer::replyTarget(const Client &client) const
{
    return client.getNick().empty() ? "*" : client.getNick();
}

bool NetworkServer::deferClose(nfds_t index, int clientFd)
{
    _closingClients.insert(clientFd);
    _pollFds[index].events &= static_cast<short>(~POLLIN);
    std::map<int, std::string>::const_iterator pending
        = _pendingWrites.find(clientFd);
    if (pending == _pendingWrites.end() || pending->second.empty())
    {
        disconnectClient(index, clientFd, "Connection closed", true);
        return false;
    }
    _pollFds[index].events |= POLLOUT;
    return true;
}

bool NetworkServer::readClient(nfds_t index, int clientFd, bool peerHangup)
{
    std::size_t received = 0;

    while (received < IO_BUDGET)
    {
        char buffer[READ_SIZE];
        const ssize_t count = recv(clientFd, buffer, sizeof(buffer), 0);

        if (count == 0)
            return deferClose(index, clientFd);
        if (count < 0)
        {
            if (errno == EINTR)
                continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                return peerHangup ? deferClose(index, clientFd) : true;
            disconnectClient(index, clientFd, "Read error", true);
            return false;
        }
        received += static_cast<std::size_t>(count);

        ClientMap::iterator clientIt = _clients.find(clientFd);
        if (clientIt == _clients.end())
        {
            disconnectClient(index, clientFd, "Internal state error", false);
            return false;
        }

        IrcProtocolResult result = _protocol.consume(
            clientFd, buffer, static_cast<std::size_t>(count));
        Client &client = *clientIt->second;
        for (std::vector<IrcMessage>::const_iterator it = result.messages.begin();
             it != result.messages.end(); ++it)
        {
            if (!_dispatcher.dispatch(_commandExecutor, client, *it))
                client.sendMsg(Reply::unknownCommand(_serverName,
                                                      replyTarget(client),
                                                      it->command));
            if (client.shouldDisconnect())
            {
                disconnectClient(index, clientFd, client.getQuitReason(), true);
                return false;
            }
        }

        if (result.oversizedLines != 0)
            client.sendMsg(":" + _serverName + " 417 " + replyTarget(client)
                           + " :Input line was too long");
    }
    return true;
}

void NetworkServer::queueMessage(int clientFd, const std::string &message)
{
    if (message.empty() || _clients.find(clientFd) == _clients.end())
        return;
    std::string &pending = _pendingWrites[clientFd];
    if (message.size() > MAX_PENDING_WRITE
        || pending.size() > MAX_PENDING_WRITE - message.size())
    {
        _overflowClients.insert(clientFd);
        return;
    }
    pending += message;
    for (nfds_t i = 1; i < _pollCount; ++i)
    {
        if (_pollFds[i].fd == clientFd)
        {
            _pollFds[i].events |= POLLOUT;
            return;
        }
    }
}

bool NetworkServer::flushClient(nfds_t index, int clientFd)
{
    std::map<int, std::string>::iterator pending = _pendingWrites.find(clientFd);
    if (pending == _pendingWrites.end() || pending->second.empty())
    {
        _pollFds[index].events &= static_cast<short>(~POLLOUT);
        if (_closingClients.count(clientFd) != 0)
        {
            disconnectClient(index, clientFd, "Connection closed", true);
            return false;
        }
        return true;
    }

    std::size_t written = 0;
    while (!pending->second.empty() && written < IO_BUDGET)
    {
        const std::size_t available = IO_BUDGET - written;
        const std::size_t request = pending->second.size() < available
            ? pending->second.size() : available;
        const ssize_t count = send(clientFd, pending->second.data(),
                                   request, 0);
        if (count > 0)
        {
            pending->second.erase(0, static_cast<std::size_t>(count));
            written += static_cast<std::size_t>(count);
            continue;
        }
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
            return true;
        disconnectClient(index, clientFd, "Write error", true);
        return false;
    }
    if (!pending->second.empty())
        return true;
    _pendingWrites.erase(pending);
    _pollFds[index].events &= static_cast<short>(~POLLOUT);
    if (_closingClients.count(clientFd) != 0)
    {
        disconnectClient(index, clientFd, "Connection closed", true);
        return false;
    }
    return true;
}

void NetworkServer::disconnectOverflowClients(void)
{
    while (!_overflowClients.empty())
    {
        const int clientFd = *_overflowClients.begin();
        _overflowClients.erase(_overflowClients.begin());
        for (nfds_t index = 1; index < _pollCount; ++index)
        {
            if (_pollFds[index].fd == clientFd)
            {
                disconnectClient(index, clientFd,
                                 "Output queue limit exceeded", true);
                break;
            }
        }
    }
}

void NetworkServer::removePollFd(nfds_t index)
{
    for (nfds_t i = index; i + 1 < _pollCount; ++i)
        _pollFds[i] = _pollFds[i + 1];
    if (_pollCount != 0)
        --_pollCount;
    std::memset(&_pollFds[_pollCount], 0, sizeof(_pollFds[_pollCount]));
}

void NetworkServer::disconnectClient(nfds_t index, int clientFd,
                                     const std::string &reason, bool announce)
{
    ClientMap::iterator found = _clients.find(clientFd);
    if (found != _clients.end())
    {
        Client *client = found->second;
        const std::vector<Channel *> joined = client->getChannels();
        std::set<int> recipients;

        if (announce && !client->getNick().empty())
        {
            for (std::vector<Channel *>::const_iterator ch = joined.begin();
                 ch != joined.end(); ++ch)
            {
                const std::map<int, Client *> &members = (*ch)->getMembers();
                for (std::map<int, Client *>::const_iterator member = members.begin();
                     member != members.end(); ++member)
                {
                    if (member->first != clientFd)
                        recipients.insert(member->first);
                }
            }
            const std::string message = ":" + client->getPrefix()
                + " QUIT :" + (reason.empty() ? "Connection closed" : reason);
            for (std::set<int>::const_iterator fd = recipients.begin();
                 fd != recipients.end(); ++fd)
            {
                ClientMap::iterator recipient = _clients.find(*fd);
                if (recipient != _clients.end())
                    recipient->second->sendMsg(message);
            }
        }

        for (std::vector<Channel *>::const_iterator ch = joined.begin();
             ch != joined.end(); ++ch)
        {
            Channel *channel = *ch;
            channel->removeMember(client);
            client->leaveChannel(channel);
            if (channel->isEmpty())
            {
                for (ChannelMap::iterator item = _channels.begin();
                     item != _channels.end(); ++item)
                {
                    if (item->second == channel)
                    {
                        _channels.erase(item);
                        break;
                    }
                }
                delete channel;
            }
        }
        for (ChannelMap::iterator ch = _channels.begin(); ch != _channels.end(); ++ch)
            ch->second->removeInvited(clientFd);

        _clients.erase(found);
        delete client;
    }

    _protocol.removeClient(clientFd);
    _peerAddresses.erase(clientFd);
    _pendingWrites.erase(clientFd);
    _closingClients.erase(clientFd);
    _overflowClients.erase(clientFd);
    close(clientFd);
    removePollFd(index);
}

void NetworkServer::checkEvents(void)
{
    nfds_t index = 0;

    while (index < _pollCount)
    {
        const int fd = _pollFds[index].fd;
        const short events = _pollFds[index].revents;

        if (fd == _listenFd)
        {
            if (events & POLLIN)
                acceptClients();
            if (events & (POLLERR | POLLHUP | POLLNVAL))
                throw ServerException("ERROR: listening socket failed");
            ++index;
            continue;
        }

        bool alive = true;
        if (_closingClients.count(fd) == 0 && (events & (POLLIN | POLLHUP)))
            alive = readClient(index, fd, (events & POLLHUP) != 0);
        if (alive && (events & (POLLERR | POLLNVAL)))
        {
            disconnectClient(index, fd, "Connection closed", true);
            alive = false;
        }
        if (alive && (events & POLLOUT))
            alive = flushClient(index, fd);
        if (alive)
            ++index;
    }
    disconnectOverflowClients();
}

void NetworkServer::pollClients(void)
{
    while (!_stopRequested)
    {
        const int result = poll(_pollFds, _pollCount, -1);
        if (result < 0)
        {
            if (errno == EINTR)
            {
                if (_stopRequested)
                    break;
                continue;
            }
            throw ServerException("ERROR: poll() failed: " + std::string(std::strerror(errno)));
        }
        if (_stopRequested)
            break;
        checkEvents();
    }
}

void NetworkServer::destroyState(void)
{
    while (_pollCount > 1)
        disconnectClient(1, _pollFds[1].fd, "Server shutting down", false);
    for (ChannelMap::iterator it = _channels.begin(); it != _channels.end(); ++it)
        delete it->second;
    _channels.clear();
    if (_listenFd != -1)
    {
        close(_listenFd);
        _listenFd = -1;
    }
    _pollCount = 0;
}

NetworkServer::NetworkServer(char **argv)
    : _serverAddressLength(0), _pollCount(0), _listenFd(-1), _port(0),
      _serverName("ft_irc.local"),
      _commandExecutor(_clients, _channels, _serverName, _password)
{
    parseInput(argv);
    _commandExecutor.bindAll(_dispatcher);
    _stopRequested = 0;
    if (std::signal(SIGPIPE, SIG_IGN) == SIG_ERR
        || std::signal(SIGINT, &NetworkServer::handleStopSignal) == SIG_ERR
        || std::signal(SIGTERM, &NetworkServer::handleStopSignal) == SIG_ERR)
        throw ServerException("ERROR: signal setup failed");
    try
    {
        createServerSocket();
    }
    catch (...)
    {
        destroyState();
        throw;
    }
}

NetworkServer::~NetworkServer()
{
    destroyState();
}

void NetworkServer::run(void)
{
    pollClients();
}
