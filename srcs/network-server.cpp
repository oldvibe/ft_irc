#include "../inc/network-server.hpp"
#include "../inc/Channel.hpp"
#include "../inc/Client.hpp"
#include "../inc/Replies.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <iostream>
#include <set>
#include <signal.h>
#include <unistd.h>

volatile sig_atomic_t NetworkServer::stop_signal = 0;

static void handle_sigint(int)
{
    NetworkServer::stop_signal = 1;
}

void signal_setup(void)
{
    NetworkServer::stop_signal = 0;

    struct sigaction ignore_pipe;
    std::memset(&ignore_pipe, 0, sizeof(ignore_pipe));
    ignore_pipe.sa_handler = SIG_IGN;
    sigemptyset(&ignore_pipe.sa_mask);
    if (sigaction(SIGPIPE, &ignore_pipe, NULL) == -1)
        throw NetworkServer::ServerException(
            "ERROR: SIGPIPE setup failed: "
            + std::string(std::strerror(errno)));

    struct sigaction handle_stop;
    std::memset(&handle_stop, 0, sizeof(handle_stop));
    handle_stop.sa_handler = handle_sigint;
    sigemptyset(&handle_stop.sa_mask);
    if (sigaction(SIGINT, &handle_stop, NULL) == -1
        || sigaction(SIGTERM, &handle_stop, NULL) == -1)
        throw NetworkServer::ServerException(
            "ERROR: stop signal setup failed: "
            + std::string(std::strerror(errno)));
}

void NetworkServer::parse_input(char **argv)
{
    char *endptr = NULL;

    errno = 0;
    const long temp_port = std::strtol(argv[1], &endptr, 10);
    if (errno == ERANGE || endptr == argv[1] || *endptr != '\0'
        || temp_port < 1 || temp_port > 65535)
        throw PortInputException();
    port = static_cast<int>(temp_port);
    password = argv[2];
    if (password.empty())
        throw PasswordInputException();
}

void NetworkServer::server_socket(void)
{
    if (Listening_Socket_Fd != -1)
        return;

    Listening_Socket_Fd = socket(AF_INET, SOCK_STREAM, 0);
    if (Listening_Socket_Fd == -1)
        throw SocketCreationException();

    int option_v = 1;
    if (setsockopt(Listening_Socket_Fd, SOL_SOCKET, SO_REUSEADDR,
                   &option_v, sizeof(option_v)) == -1)
        throw SetSocketOptionError();
    if (fcntl(Listening_Socket_Fd, F_SETFL, O_NONBLOCK) == -1)
        throw SocketCreationException();

    SetServerInfosStruct();
    if (bind(Listening_Socket_Fd,
             reinterpret_cast<struct sockaddr *>(&server_infos),
             server_infos_len) == -1)
        throw BindException();
    if (listen(Listening_Socket_Fd, BACKLOG) == -1)
        throw ListenException();

    Clients_Poll_Fds.clear();
    Poll_Vector_Insert(Listening_Socket_Fd);
}

void NetworkServer::Poll_Vector_Insert(int socket_fd)
{
    if (Clients_Poll_Fds.size() >= MAX_CLIENTS)
        throw FullPollException();

    struct pollfd new_element;
    new_element.fd = socket_fd;
    new_element.events = POLLIN;
    new_element.revents = 0;
    Clients_Poll_Fds.push_back(new_element);
}

void NetworkServer::print_logs(int client_fd, int flag)
{
    const std::time_t raw_time = std::time(NULL);
    const struct tm *time_info = std::localtime(&raw_time);
    char log_buffer[22];

    if (time_info != NULL)
        std::strftime(log_buffer, sizeof(log_buffer),
                      "[%Y-%m-%d %H:%M:%S]", time_info);
    else
        std::strcpy(log_buffer, "[unknown time]");

    std::map<int, std::string>::const_iterator found
        = usersXinfos.find(client_fd);
    const std::string ip = found == usersXinfos.end()
        ? "unknown" : found->second;
    const char *message = flag
        ? " - Connection established"
        : " - Connection closed";
    std::cout << "[" << ip << "] " << log_buffer
              << message << std::endl;
}

void NetworkServer::process_new_client(void)
{
    client_infos_len = sizeof(client_infos);
    const int client_fd = accept(
        Listening_Socket_Fd,
        reinterpret_cast<struct sockaddr *>(&client_infos),
        &client_infos_len);

    // One listener readiness event permits exactly one accept call.
    if (client_fd == -1)
        return;
    if (Clients_Poll_Fds.size() >= MAX_CLIENTS)
    {
        close(client_fd);
        return;
    }
    if (fcntl(client_fd, F_SETFL, O_NONBLOCK) == -1)
    {
        close(client_fd);
        return;
    }

    char ip_address[INET_ADDRSTRLEN];
    const char *converted = inet_ntop(AF_INET, &client_infos.sin_addr,
                                      ip_address, sizeof(ip_address));
    if (converted == NULL)
    {
        close(client_fd);
        return;
    }

    Client *client = NULL;
    bool client_inserted = false;
    try
    {
        client = new Client(client_fd, this);
        client->setHostname(ip_address);
        if (!clients.insert(std::make_pair(client_fd, client)).second)
            throw ServerException("ERROR: duplicate client descriptor");
        client_inserted = true;
        if (!usersXinfos.insert(
                std::make_pair(client_fd, std::string(ip_address))).second)
            throw ServerException("ERROR: duplicate peer descriptor");
        Poll_Vector_Insert(client_fd);
    }
    catch (...)
    {
        if (client_inserted)
            clients.erase(client_fd);
        usersXinfos.erase(client_fd);
        delete client;
        close(client_fd);
        throw;
    }
    print_logs(client_fd, 1);
}

std::string NetworkServer::reply_target(const Client &client) const
{
    return client.getNick().empty() ? "*" : client.getNick();
}

bool NetworkServer::defer_close(unsigned int &Poll_Fds_Index,
                                int sockclient_fd)
{
    closing_clients.insert(sockclient_fd);
    Clients_Poll_Fds[Poll_Fds_Index].events
        &= static_cast<short>(~POLLIN);
    std::map<int, std::string>::const_iterator pending
        = pending_writes.find(sockclient_fd);
    if (pending == pending_writes.end() || pending->second.empty())
    {
        disconnected_client(Poll_Fds_Index, sockclient_fd,
                            "Connection closed", true);
        return false;
    }
    Clients_Poll_Fds[Poll_Fds_Index].events |= POLLOUT;
    return true;
}

bool NetworkServer::process_existing_client(
    unsigned int &Poll_Fds_Index, int sockclient_fd)
{
    char buffer[readsize];
    const ssize_t bytes_readed = recv(sockclient_fd, buffer,
                                      sizeof(buffer), 0);

    // One client readiness event permits exactly one recv call.
    if (bytes_readed == 0)
        return !defer_close(Poll_Fds_Index, sockclient_fd);
    if (bytes_readed < 0)
    {
        disconnected_client(Poll_Fds_Index, sockclient_fd,
                            "Read error", true);
        return true;
    }

    ClientMap::iterator client_found = clients.find(sockclient_fd);
    if (client_found == clients.end())
    {
        disconnected_client(Poll_Fds_Index, sockclient_fd,
                            "Internal state error", false);
        return true;
    }

    IrcProtocolResult result = protocol.consume(
        sockclient_fd, buffer, static_cast<std::size_t>(bytes_readed));
    Client &client = *client_found->second;
    for (std::vector<IrcMessage>::const_iterator message
             = result.messages.begin();
         message != result.messages.end(); ++message)
    {
        if (!dispatcher.dispatch(command_executor, client, *message))
            client.sendMsg(Reply::unknownCommand(
                server_name, reply_target(client), message->command));
        if (client.shouldDisconnect())
        {
            disconnected_client(Poll_Fds_Index, sockclient_fd,
                                client.getQuitReason(), true);
            return true;
        }
    }

    if (result.oversizedLines != 0)
        client.sendMsg(":" + server_name + " 417 "
                       + reply_target(client)
                       + " :Input line was too long");
    return false;
}

void NetworkServer::send_response(int sockclient_fd,
                                  const std::string &response)
{
    if (response.empty() || clients.find(sockclient_fd) == clients.end())
        return;

    std::string &pending = pending_writes[sockclient_fd];
    if (response.size() > MAX_PENDING_WRITE
        || pending.size() > MAX_PENDING_WRITE - response.size())
    {
        overflow_clients.insert(sockclient_fd);
        return;
    }
    pending += response;
    for (unsigned int index = 1;
         index < Clients_Poll_Fds.size(); ++index)
    {
        if (Clients_Poll_Fds[index].fd == sockclient_fd)
        {
            Clients_Poll_Fds[index].events |= POLLOUT;
            return;
        }
    }
}

void NetworkServer::queueMessage(int client_fd,
                                 const std::string &message)
{
    send_response(client_fd, message);
}

void NetworkServer::flush_pending_writes(
    unsigned int &Poll_Fds_Index, int sockclient_fd)
{
    std::map<int, std::string>::iterator pending
        = pending_writes.find(sockclient_fd);
    if (pending == pending_writes.end() || pending->second.empty())
    {
        Clients_Poll_Fds[Poll_Fds_Index].events
            &= static_cast<short>(~POLLOUT);
        if (closing_clients.count(sockclient_fd) != 0)
        {
            disconnected_client(Poll_Fds_Index, sockclient_fd,
                                "Connection closed", true);
            return;
        }
        return;
    }

    const std::size_t requested_size
        = pending->second.size() < WRITE_SIZE
        ? pending->second.size() : WRITE_SIZE;
    const ssize_t bytes_sent = send(sockclient_fd,
                                    pending->second.data(),
                                    requested_size, 0);

    // One writable readiness event permits exactly one send call.
    if (bytes_sent <= 0)
    {
        disconnected_client(Poll_Fds_Index, sockclient_fd,
                            "Write error", true);
        return;
    }

    pending->second.erase(0, static_cast<std::size_t>(bytes_sent));
    if (!pending->second.empty())
        return;

    pending_writes.erase(pending);
    Clients_Poll_Fds[Poll_Fds_Index].events
        &= static_cast<short>(~POLLOUT);
    if (closing_clients.count(sockclient_fd) != 0)
    {
        disconnected_client(Poll_Fds_Index, sockclient_fd,
                            "Connection closed", true);
        return;
    }
}

void NetworkServer::disconnect_overflow_clients(void)
{
    while (!overflow_clients.empty())
    {
        const int client_fd = *overflow_clients.begin();
        overflow_clients.erase(overflow_clients.begin());
        for (unsigned int Poll_Fds_Index = 1;
             Poll_Fds_Index < Clients_Poll_Fds.size();
             ++Poll_Fds_Index)
        {
            if (Clients_Poll_Fds[Poll_Fds_Index].fd == client_fd)
            {
                disconnected_client(Poll_Fds_Index, client_fd,
                                    "Output queue limit exceeded", true);
                break;
            }
        }
    }
}

void NetworkServer::disconnected_client(
    unsigned int &Poll_Fds_Index, int sockclient_fd)
{
    disconnected_client(Poll_Fds_Index, sockclient_fd,
                        "Connection closed", true);
}

void NetworkServer::disconnected_client(
    unsigned int &Poll_Fds_Index, int sockclient_fd,
    const std::string &reason, bool announce)
{
    ClientMap::iterator found = clients.find(sockclient_fd);
    if (found != clients.end())
    {
        Client *client = found->second;
        const std::vector<Channel *> joined = client->getChannels();
        std::set<int> recipients;

        if (announce && !client->getNick().empty())
        {
            for (std::vector<Channel *>::const_iterator channel
                     = joined.begin();
                 channel != joined.end(); ++channel)
            {
                const std::map<int, Client *> &members
                    = (*channel)->getMembers();
                for (std::map<int, Client *>::const_iterator member
                         = members.begin();
                     member != members.end(); ++member)
                {
                    if (member->first != sockclient_fd)
                        recipients.insert(member->first);
                }
            }
            const std::string message = ":" + client->getPrefix()
                + " QUIT :"
                + (reason.empty() ? "Connection closed" : reason);
            for (std::set<int>::const_iterator fd = recipients.begin();
                 fd != recipients.end(); ++fd)
            {
                ClientMap::iterator recipient = clients.find(*fd);
                if (recipient != clients.end())
                    recipient->second->sendMsg(message);
            }
        }

        for (std::vector<Channel *>::const_iterator channel
                 = joined.begin();
             channel != joined.end(); ++channel)
        {
            Channel *current_channel = *channel;
            current_channel->removeMember(client);
            client->leaveChannel(current_channel);
            if (current_channel->isEmpty())
            {
                for (ChannelMap::iterator item = channels.begin();
                     item != channels.end(); ++item)
                {
                    if (item->second == current_channel)
                    {
                        channels.erase(item);
                        break;
                    }
                }
                delete current_channel;
            }
        }
        for (ChannelMap::iterator channel = channels.begin();
             channel != channels.end(); ++channel)
            channel->second->removeInvited(sockclient_fd);

        clients.erase(found);
        delete client;
    }

    protocol.removeClient(sockclient_fd);
    print_logs(sockclient_fd, 0);
    usersXinfos.erase(sockclient_fd);
    pending_writes.erase(sockclient_fd);
    closing_clients.erase(sockclient_fd);
    overflow_clients.erase(sockclient_fd);
    close(sockclient_fd);

    if (Poll_Fds_Index < Clients_Poll_Fds.size()
        && Clients_Poll_Fds[Poll_Fds_Index].fd == sockclient_fd)
    {
        Clients_Poll_Fds.erase(
            Clients_Poll_Fds.begin() + Poll_Fds_Index);
        return;
    }
    for (std::vector<pollfd>::iterator item
             = Clients_Poll_Fds.begin();
         item != Clients_Poll_Fds.end(); ++item)
    {
        if (item->fd == sockclient_fd)
        {
            Clients_Poll_Fds.erase(item);
            return;
        }
    }
}

void NetworkServer::check_revents(void)
{
    unsigned int Poll_Fds_Index = 0;

    while (Poll_Fds_Index < Clients_Poll_Fds.size())
    {
        const int socket_fd = Clients_Poll_Fds[Poll_Fds_Index].fd;
        const short returned_events
            = Clients_Poll_Fds[Poll_Fds_Index].revents;

        if (socket_fd == Listening_Socket_Fd)
        {
            if (returned_events & POLLIN)
                process_new_client();
            if (returned_events & (POLLERR | POLLHUP | POLLNVAL))
                throw ServerException("ERROR: listening socket failed");
            ++Poll_Fds_Index;
            continue;
        }

        bool client_is_alive = true;
        if (closing_clients.count(socket_fd) == 0
            && (returned_events & (POLLIN | POLLHUP)))
        {
            client_is_alive = !process_existing_client(
                Poll_Fds_Index, socket_fd);
        }
        if (client_is_alive
            && (returned_events & (POLLERR | POLLNVAL)))
        {
            disconnected_client(Poll_Fds_Index, socket_fd,
                                "Connection closed", true);
            client_is_alive = false;
        }
        if (client_is_alive && (returned_events & POLLOUT))
        {
            flush_pending_writes(Poll_Fds_Index, socket_fd);
            client_is_alive
                = Poll_Fds_Index < Clients_Poll_Fds.size()
                && Clients_Poll_Fds[Poll_Fds_Index].fd == socket_fd;
        }
        if (client_is_alive)
            ++Poll_Fds_Index;
    }
    disconnect_overflow_clients();
}

void NetworkServer::poll_clients(void)
{
    if (Listening_Socket_Fd == -1)
        server_socket();

    while (!stop_signal)
    {
        const int poll_result = poll(
            &Clients_Poll_Fds[0],
            static_cast<nfds_t>(Clients_Poll_Fds.size()), -1);
        if (poll_result < 0)
        {
            if (errno == EINTR)
            {
                if (stop_signal)
                    break;
                continue;
            }
            throw PollException();
        }
        if (stop_signal)
            break;
        check_revents();
    }
}

void NetworkServer::destroy_state(void)
{
    while (Clients_Poll_Fds.size() > 1)
    {
        unsigned int Poll_Fds_Index = 1;
        disconnected_client(Poll_Fds_Index,
                            Clients_Poll_Fds[Poll_Fds_Index].fd,
                            "Server shutting down", false);
    }
    for (ChannelMap::iterator channel = channels.begin();
         channel != channels.end(); ++channel)
        delete channel->second;
    channels.clear();

    if (Listening_Socket_Fd != -1)
    {
        close(Listening_Socket_Fd);
        Listening_Socket_Fd = -1;
    }
    Clients_Poll_Fds.clear();
}

NetworkServer::NetworkServer(char **argv)
    : server_infos_len(0), client_infos_len(0),
      Listening_Socket_Fd(-1), port(0),
      server_name("ft_irc.local"),
      command_executor(clients, channels, server_name, password)
{
    std::memset(&server_infos, 0, sizeof(server_infos));
    std::memset(&client_infos, 0, sizeof(client_infos));
    parse_input(argv);
    command_executor.bindAll(dispatcher);
}

NetworkServer::~NetworkServer()
{
    destroy_state();
}

void NetworkServer::run(void)
{
    signal_setup();
    server_socket();
    poll_clients();
}
