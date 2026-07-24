#include "../inc/network-server.hpp"

volatile sig_atomic_t NetworkServer::stop_signal = 0;

static void handle_sigint(int)
{
    NetworkServer::stop_signal = 1;
}

void signal_setup()
{
    struct sigaction ignore_pipe;
    ignore_pipe.__sigaction_u.__sa_handler = SIG_IGN;
    ignore_pipe.sa_flags = 0;
    sigemptyset(&ignore_pipe.sa_mask);
    if (sigaction(SIGPIPE, &ignore_pipe, NULL) == -1)
        std::cerr << "sigaction occurred an error" << std::endl;

    struct sigaction handle_int;
    handle_int.__sigaction_u.__sa_handler = handle_sigint;
    handle_int.sa_flags = 0;
    sigemptyset(&handle_int.sa_mask);
    if (sigaction(SIGINT, &handle_int, NULL) == -1)
        std::cerr << "sigaction occurred an error" << std::endl;
}

void NetworkServer::parse_input(char **argv)
{
    char *endptr;
    long temp_port = strtol(argv[1], &endptr, 10);
    if (temp_port < 1 || temp_port > 65535 || endptr[0] != '\0')
        throw NetworkServer::PortInputException();
    port = (int)temp_port;

    password = argv[2];
    if (password.empty())
        throw NetworkServer::PasswordInputException();
}

void NetworkServer::server_socket()
{
    Listening_Socket_Fd = socket(AF_INET, SOCK_STREAM, 0);
    if (Listening_Socket_Fd == -1)
        throw SocketCreationException();
    SetServerInfosStruct();
    int option_v = 1;
    if (setsockopt(Listening_Socket_Fd, SOL_SOCKET, SO_REUSEADDR, &option_v, sizeof(option_v)))
        throw SetSocketOptionError();
    // setsockopt(Listening_Socket_Fd, SOL_SOCKET, SO_REUSEPORT, &i, sizeof(i));
    if (fcntl(Listening_Socket_Fd, F_SETFL, O_NONBLOCK) == -1) // this one is for macOS for handling the behaviour of I/O stream from hunging to returning the error immediatly
        throw SocketCreationException();
    if (bind(Listening_Socket_Fd, (struct sockaddr *)&server_infos, server_infos_len) == -1)
        throw BindException();
    if (listen(Listening_Socket_Fd, BACKLOG) == -1)
        throw ListenException();
    Poll_Vector_Insert(Listening_Socket_Fd);
}

void NetworkServer::Poll_Vector_Insert(int socket_fd)
{
    pollfd new_element;
    new_element.fd = socket_fd;
    new_element.events = POLLIN;
    new_element.revents = 0;
    Clients_Poll_Fds.push_back(new_element);
}

void NetworkServer::print_logs(int client_fd, int flag)
{
    std::time_t rawTime = std::time(NULL);
    struct tm *timeInfo = std::localtime(&rawTime);
    char logBuffer[22];
    std::strftime(logBuffer, sizeof(logBuffer), "[%Y-%m-%d %H:%M:%S]", timeInfo);

    std::map<int, std::string>::const_iterator it = usersXinfos.find(client_fd);
    std::string ip = (it != usersXinfos.end()) ? it->second : "unknown";
    std::string msg = flag ? " - Connection Established Successfully !"
                           : " - Connection Closed, Client Disconnected !";

    std::cout << "[" << ip << "] - " << logBuffer << msg << std::endl;
}

void NetworkServer::process_new_client(void)
{
    int client_fd = 0;
    client_infos_len = sizeof(client_infos);

    if ((client_fd = accept(Listening_Socket_Fd, (struct sockaddr *)&client_infos, &client_infos_len)) == -1)
        throw AcceptException();

    if (fcntl(client_fd, F_SETFL, O_NONBLOCK) == -1)
    {
        close(client_fd);
        throw SocketCreationException();
    }

    if (Clients_Poll_Fds.size() >= MAX_CLIENTS)
    {
        close(client_fd);
        throw FullPollException();
    }

    char ip_address[INET_ADDRSTRLEN];
    if (inet_ntop(AF_INET, &client_infos.sin_addr, ip_address, INET_ADDRSTRLEN) == NULL)
    {
        close(client_fd);
        throw InetNtopException();
    }
    usersXinfos.insert(std::make_pair(client_fd, ip_address));
    Poll_Vector_Insert(client_fd);
    print_logs(client_fd, 1);
}

bool NetworkServer::process_existing_client(unsigned int &Poll_Fds_Index, int sockclient_fd)
{
    // existing client no accept needed but has to recv()
    ssize_t bytes_readed = 0;
    char buffer[readsize];

    bytes_readed = recv(sockclient_fd, buffer, readsize - 1, 0);
    if (bytes_readed <= 0)
    {
        if (bytes_readed == 0)
        {
            disconnected_client(Poll_Fds_Index, sockclient_fd);
            return true;
        }
        else if (bytes_readed == -1)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                return false;
            else
                throw RecvSyscallException();
        }
    }
    else
        buffer[bytes_readed] = '\0';

    // for testing, uncomment those two lines below : the first for debuging the second for sending the response
    // std::cout << "the size is: " << bytes_readed << " the value: " << buffer << std::endl;
    // std::string str = "you are welcome\r\n";
    // send_response(sockclient_fd, str);

    // for yassine this below is the function name to use
    // the arguments given are the buffer which is the bytes readed from the packet arrived (message)
    // could be not the whole message you must look for delimiter (\r\n) i think !
    // and the sockclient_fd is the file descriptor of the socket between client-server
    // parse_buffer(buffer, sockclient_fd);
    return false;
}

void NetworkServer::disconnected_client(unsigned int &Poll_Fds_Index, int sockclient_fd)
{
    // for yahya this below is the function name to use
    // the argument given is the file descriptor of the socket between client-server
    // remove_client(sockclient_fd);
    print_logs(sockclient_fd, 0);
    usersXinfos.erase(sockclient_fd);
    pending_writes.erase(sockclient_fd);
    close(sockclient_fd);
    Clients_Poll_Fds.erase(Clients_Poll_Fds.begin() + Poll_Fds_Index);
    Poll_Fds_Index--;
    // std::cout << "the client FD[" << sockclient_fd << "] disconnected !" << std::endl;
}

void NetworkServer::flush_pending_writes(unsigned int &Poll_Fds_Index, int sockclient_fd)
{
    std::map<int, std::string>::iterator it = pending_writes.find(sockclient_fd);
    if (it == pending_writes.end() || it->second.empty())
        return;

    size_t sent = 0;
    while (sent < it->second.size())
    {
        ssize_t bytes_sent = ::send(sockclient_fd,
                                    it->second.c_str() + sent,
                                    it->second.size() - sent, 0);
        if (bytes_sent < 0)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK) // buffer full — keep POLLOUT on, try next time
                break;
            if (errno == EPIPE || errno == ECONNRESET)
            {
                pending_writes.erase(it);
                Clients_Poll_Fds[Poll_Fds_Index].events &= ~POLLOUT;
                return;
            }
            throw SendSyscallException();
        }
        sent += static_cast<size_t>(bytes_sent);
    }

    if (sent == it->second.size())
    {
        pending_writes.erase(it);
        Clients_Poll_Fds[Poll_Fds_Index].events &= ~POLLOUT; // buffer fully sent — disable POLLOUT exclude only POLLOUT
    }
    else
        it->second.erase(0, sent);
}

void NetworkServer::send_response(int sockclient_fd, const std::string &response)
{
    if (response.empty() || response.size() == 0)
        return;
    pending_writes[sockclient_fd] += response;
    for (unsigned int i = 0; i < Clients_Poll_Fds.size(); i++)
    {
        if (Clients_Poll_Fds[i].fd == sockclient_fd)
        {
            Clients_Poll_Fds[i].events |= POLLOUT;
            break;
        }
    }
}

void NetworkServer::check_revents(void)
{
    for (unsigned int i = 0; i < Clients_Poll_Fds.size(); i++)
    {
        try
        {
            if (Clients_Poll_Fds[i].revents & (POLLERR | POLLNVAL))
            {
                disconnected_client(i, Clients_Poll_Fds[i].fd);
                continue;
            }

            if (Clients_Poll_Fds[i].fd == Listening_Socket_Fd)
            {
                if (Clients_Poll_Fds[i].revents & POLLIN)
                    process_new_client();
                continue;
            }

            if (Clients_Poll_Fds[i].revents & (POLLIN | POLLHUP))
                if (process_existing_client(i, Clients_Poll_Fds[i].fd))
                    continue;

            if (Clients_Poll_Fds[i].revents & POLLOUT)
                flush_pending_writes(i, Clients_Poll_Fds[i].fd);
        }
        catch (const std::exception &e)
        {
            std::cerr << e.what() << '\n';
        }
    }
}

void NetworkServer::poll_clients(void)
{
    while (!stop_signal)
    {
        if (poll(&Clients_Poll_Fds[0], Clients_Poll_Fds.size(), -1) == -1 && errno != EINTR) // wait forever until an event happens
            throw PollException();
        check_revents();
    }
}

NetworkServer::NetworkServer(char **argv)
{
    parse_input(argv);
}

NetworkServer::~NetworkServer()
{
    for (size_t i = 0; i < Clients_Poll_Fds.size(); i++)
        close(Clients_Poll_Fds[i].fd);
    std::cout << "\nServer Shuting Down !" << std::endl;
}