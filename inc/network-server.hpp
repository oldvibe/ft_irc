#ifndef NETWORK_SERVER_HPP
#define NETWORK_SERVER_HPP

#include <iostream>
#include <fstream>
#include <unistd.h>
#include <string>
#include <map>
#include <exception>
#include <cerrno>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <cstdlib>
#include <poll.h>
#include <arpa/inet.h> // use for specified address manualy and human readable ip address -> to remove
#include <cstring>
#include <fcntl.h>
#include <ctime>
#include <csignal>
#include <vector>

#define BACKLOG 15
#define MAX_CLIENTS 1024
#define readsize 4096

class NetworkServer
{
private:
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

public:
    NetworkServer(char **argv);
    ~NetworkServer();
    static volatile sig_atomic_t stop_signal;

    // setters
    void SetServerInfosStruct(void);

    // getters
    int GetPort(void) const;
    void get_stopsignal(int x);
    std::string GetPassword(void) const;

    // methods
    void parse_input(char **argv);
    void server_socket(void);
    void print_logs(int client_fd, int flag);
    void poll_clients(void);
    void check_revents(void);
    void Poll_Vector_Insert(int socket_fd);
    void flush_pending_writes(unsigned int &Poll_Fds_Index, int sockclient_fd);
    void send_response(int sockclient_fd, const std::string &response);
    void disconnected_client(unsigned int &Poll_Fds_Index, int sockclient_fd);
    void process_new_client(void);
    bool process_existing_client(unsigned int &Poll_Fds_Index, int sockclient_fd);

    class ArgumentNumberException : public std::exception
    {
        const char *what() const throw()
        {
            return "ERROR: The arguments count is invalid.\nUSAGE: ./program_name <port> <password>";
        }
    };
    class PortInputException : public std::exception
    {
        const char *what() const throw()
        {
            return "ERROR: The Provided port is invalid.";
        }
    };

    class PasswordInputException : public std::exception
    {
        const char *what() const throw()
        {
            return "ERROR: The Provided password is invalid.";
        }
    };

    class SocketCreationException : public std::exception
    {
        const char *what() const throw()
        {
            std::cerr << "ERRNO: " << strerror(errno) << std::endl;
            return "ERROR: The socket creation has been failed.";
        }
    };

    class SetSocketOptionError : public std::exception
    {
        const char *what() const throw()
        {
            std::cerr << "ERRNO: " << strerror(errno) << std::endl;
            return "Error: Setting socket options failed.";
        }
    };

    class BindException : public std::exception
    {
        const char *what() const throw()
        {
            std::cerr << "ERRNO: " << strerror(errno) << std::endl;
            return "ERROR: The Bind syscall has been failed.";
        }
    };

    class ListenException : public std::exception
    {
        const char *what() const throw()
        {
            std::cerr << "ERRNO: " << strerror(errno) << std::endl;
            return "ERROR: The Listen syscall has been failed.";
        }
    };

    class AcceptException : public std::exception
    {
        const char *what() const throw()
        {
            std::cerr << "ERRNO: " << strerror(errno) << std::endl;
            return "ERROR: The accept syscall has been failed.";
        }
    };

    class PollException : public std::exception
    {
        const char *what() const throw()
        {
            std::cerr << "ERRNO: " << strerror(errno) << std::endl;
            return "ERROR: The Poll syscall has been failed.";
        }
    };

    class InetNtopException : public std::exception
    {
        const char *what() const throw()
        {
            return "ERROR: inet_ntop Couldn't convert client address to string";
        }
    };

    class FullPollException : public std::exception
    {
        const char *what() const throw()
        {
            return "ERROR: The Poll instance has reached its maximum. try again later";
        }
    };

    class RecvSyscallException : public std::exception
    {
        const char *what() const throw()
        {
            std::cerr << "ERRNO: " << strerror(errno) << std::endl;
            return "Error: recv() syscall has been failed";
        }
    };

    class SendSyscallException : public std::exception
    {
        const char *what() const throw()
        {
            std::cerr << "ERRNO: " << strerror(errno) << std::endl;
            return "Error: send() syscall has been failed";
        }
    };
};

void signal_setup();

#endif