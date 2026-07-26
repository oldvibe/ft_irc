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
#include <vector>

#define BACKLOG 128
#define MAX_CLIENTS 1024
#define readsize 4096
#define WRITE_SIZE 65536
#define MAX_PENDING_WRITE 1048576

class NetworkServer : public ClientOutput
{
private:
    // Original network-engine state names are kept as the canonical names.
    struct sockaddr_in server_infos;
    socklen_t server_infos_len;
    struct sockaddr_in client_infos;
    socklen_t client_infos_len;
    std::map<int, std::string> usersXinfos;
    std::map<int, std::string> pending_writes;
    std::vector<pollfd> Clients_Poll_Fds;
    int Listening_Socket_Fd;
    int port;
    std::string password;

    // Integrated parser and IRC state added around the network engine.
    std::string server_name;
    std::set<int> closing_clients;
    std::set<int> overflow_clients;
    ClientMap clients;
    ChannelMap channels;
    IrcProtocol protocol;
    CommandExecutor command_executor;
    IrcCommandDispatcher dispatcher;

    NetworkServer(const NetworkServer &);
    NetworkServer &operator=(const NetworkServer &);

    bool defer_close(unsigned int &Poll_Fds_Index, int sockclient_fd);
    void disconnect_overflow_clients(void);
    void destroy_state(void);
    std::string reply_target(const Client &client) const;

public:
    explicit NetworkServer(char **argv);
    ~NetworkServer();

    static volatile sig_atomic_t stop_signal;

    // Original network-engine public vocabulary.
    void SetServerInfosStruct(void);
    int GetPort(void) const;
    std::string GetPassword(void) const;
    void get_stopsignal(int value);
    void parse_input(char **argv);
    void server_socket(void);
    void print_logs(int client_fd, int flag);
    void poll_clients(void);
    void check_revents(void);
    void Poll_Vector_Insert(int socket_fd);
    void flush_pending_writes(unsigned int &Poll_Fds_Index,
                              int sockclient_fd);
    void send_response(int sockclient_fd, const std::string &response);
    void disconnected_client(unsigned int &Poll_Fds_Index,
                             int sockclient_fd);
    void disconnected_client(unsigned int &Poll_Fds_Index,
                             int sockclient_fd,
                             const std::string &reason,
                             bool announce);
    void process_new_client(void);
    bool process_existing_client(unsigned int &Poll_Fds_Index,
                                 int sockclient_fd);

    // Adapters required by the integrated ClientOutput and current entry point.
    void queueMessage(int client_fd, const std::string &message);
    void run(void);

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
        const char *what() const throw()
        {
            return "ERROR: invalid port";
        }
    };

    class PasswordInputException : public std::exception
    {
    public:
        const char *what() const throw()
        {
            return "ERROR: invalid password";
        }
    };

    class ServerException : public std::exception
    {
    public:
        explicit ServerException(const std::string &message)
            : _message(message)
        {
        }
        virtual ~ServerException() throw() {}
        const char *what() const throw() { return _message.c_str(); }

    private:
        std::string _message;
    };

    // Compatibility exception names from the teammate branch.
    class SocketCreationException : public ServerException
    {
    public:
        SocketCreationException()
            : ServerException("ERROR: socket creation failed") {}
    };
    class SetSocketOptionError : public ServerException
    {
    public:
        SetSocketOptionError()
            : ServerException("ERROR: setting socket options failed") {}
    };
    class BindException : public ServerException
    {
    public:
        BindException() : ServerException("ERROR: bind failed") {}
    };
    class ListenException : public ServerException
    {
    public:
        ListenException() : ServerException("ERROR: listen failed") {}
    };
    class AcceptException : public ServerException
    {
    public:
        AcceptException() : ServerException("ERROR: accept failed") {}
    };
    class PollException : public ServerException
    {
    public:
        PollException() : ServerException("ERROR: poll failed") {}
    };
    class InetNtopException : public ServerException
    {
    public:
        InetNtopException()
            : ServerException("ERROR: inet_ntop failed") {}
    };
    class FullPollException : public ServerException
    {
    public:
        FullPollException()
            : ServerException("ERROR: maximum number of clients reached") {}
    };
    class RecvSyscallException : public ServerException
    {
    public:
        RecvSyscallException() : ServerException("ERROR: recv failed") {}
    };
    class SendSyscallException : public ServerException
    {
    public:
        SendSyscallException() : ServerException("ERROR: send failed") {}
    };
};

void signal_setup(void);

#endif
