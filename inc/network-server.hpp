#ifndef __NETWORK_SERVER__
#define __NETWORK_SERVER__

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
// #include <sys/epoll.h>
#include <poll.h>
#include <arpa/inet.h> // use for specified address manualy and human readable ip address -> to remove
#include <cstring>
#include <fcntl.h> // for macOS
#include <cstdlib>

#define BACKLOG 15
#define readsize 4096

class NetworkServer
{
private:
    struct sockaddr_in server_infos;
    socklen_t server_infos_len;
    struct sockaddr_in client_infos;
    socklen_t client_infos_len;
    // map data struct
    std::map<int, std::string> usersXinfos;
    std::map<int, std::string> pending_writes;
    // those two vars below are for the poll()
    pollfd clients_Pfds[BACKLOG];
    nfds_t clients_Pfds_counter;
    int main_socket_fd;
    int port;
    std::string password;

public:
    NetworkServer(char **argv);
    // ~NetworkServer();

    // setters
    void SetServerInfosStruct(void);

    // getters
    int GetPort(void) const;
    std::string GetPassword(void) const;

    // methods
    void parse_input(char **argv);
    void server_socket(void);
    void poll_clients(void);
    void check_revents(void);
    void flush_pending_writes(unsigned int &clients_Pfds_index, int sockclient_fd);
    void send_response(int sockclient_fd, std::string response);
    void disconnected_client(unsigned int &clients_Pfds_index, int sockclient_fd);
    void process_new_client(void);
    void process_existing_client(unsigned int &clients_Pfds_index, int sockclient_fd);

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

#endif