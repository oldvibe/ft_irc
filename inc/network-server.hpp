#ifndef NETWORK_SERVER_HPP
#define NETWORK_SERVER_HPP

#include "../ClientOutput.hpp"
#include "../CommandExecutor.hpp"
#include "irc-protocol.hpp"

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <iostream>
#include <map>
#include <netinet/in.h>
#include <poll.h>
#include <set>
#include <string>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define BACKLOG 128
#define MAX_POLL_FDS 1024
#define READ_SIZE 4096
#define IO_BUDGET 65536
#define MAX_PENDING_WRITE 1048576

class NetworkServer : public ClientOutput
{
public:
    explicit NetworkServer(char **argv);
    ~NetworkServer();

    void run(void);
    int GetPort(void) const;
    std::string GetPassword(void) const;
    void queueMessage(int clientFd, const std::string &message);

    class ArgumentNumberException : public std::exception
    {
    public:
        const char *what() const throw()
        {
            return "ERROR: invalid arguments. Usage: ./ircserv <port> <password>";
        }
    };

    class PortInputException : public std::exception
    {
    public:
        const char *what() const throw() { return "ERROR: invalid port"; }
    };

    class PasswordInputException : public std::exception
    {
    public:
        const char *what() const throw() { return "ERROR: invalid password"; }
    };

    class ServerException : public std::exception
    {
    public:
        explicit ServerException(const std::string &message) : _message(message) {}
        virtual ~ServerException() throw() {}
        const char *what() const throw() { return _message.c_str(); }

    private:
        std::string _message;
    };

private:
    struct sockaddr_in _serverAddress;
    socklen_t _serverAddressLength;
    struct pollfd _pollFds[MAX_POLL_FDS];
    nfds_t _pollCount;
    int _listenFd;
    int _port;
    std::string _password;
    std::string _serverName;

    std::map<int, std::string> _peerAddresses;
    std::map<int, std::string> _pendingWrites;
    std::set<int> _closingClients;
    std::set<int> _overflowClients;
    ClientMap _clients;
    ChannelMap _channels;
    IrcProtocol _protocol;
    CommandExecutor _commandExecutor;
    IrcCommandDispatcher _dispatcher;

    static volatile sig_atomic_t _stopRequested;

    NetworkServer(const NetworkServer &);
    NetworkServer &operator=(const NetworkServer &);

    static void handleStopSignal(int signalNumber);
    void parseInput(char **argv);
    void setServerAddress(void);
    void createServerSocket(void);
    void pollClients(void);
    void checkEvents(void);
    void acceptClients(void);
    bool readClient(nfds_t index, int clientFd, bool peerHangup);
    bool flushClient(nfds_t index, int clientFd);
    bool deferClose(nfds_t index, int clientFd);
    void disconnectOverflowClients(void);
    void disconnectClient(nfds_t index, int clientFd,
                          const std::string &reason, bool announce);
    void removePollFd(nfds_t index);
    void destroyState(void);
    std::string replyTarget(const Client &client) const;
};

#endif
