#include "../inc/network-server.hpp"

void NetworkServer::parse_input(char **argv)
{
    char *endptr;
    long temp_port = strtol(argv[1], &endptr, 0);
    if (temp_port < 1 || temp_port > 65535 || endptr[0] != '\0')
        throw NetworkServer::PortInputException();
    port = (int)temp_port;

    password = argv[2];
    if (password.empty())
        throw NetworkServer::PasswordInputException();
}

void NetworkServer::server_socket()
{
    main_socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (main_socket_fd == -1)
        throw SocketCreationException();
    SetServerInfosStruct();
    int option_v = 1;
    if (setsockopt(main_socket_fd, SOL_SOCKET, SO_REUSEADDR, &option_v, sizeof(option_v)))
        throw SetSocketOptionError();
    // setsockopt(main_socket_fd, SOL_SOCKET, SO_REUSEPORT, &i, sizeof(i));
    if (fcntl(main_socket_fd, F_SETFL, O_NONBLOCK) == -1) // this one is for macOS for handling the behaviour of I/O stream from hunging to returning the error immediatly
        throw SocketCreationException();
    if (bind(main_socket_fd, (struct sockaddr *)&server_infos, server_infos_len) == -1)
        throw BindException();
    if (listen(main_socket_fd, BACKLOG) == -1)
        throw ListenException();
    memset(&clients_Pfds, 0, sizeof(clients_Pfds));
    clients_Pfds[0].fd = main_socket_fd;
    clients_Pfds[0].events = POLLIN;
    clients_Pfds_counter = 1;
}

void NetworkServer::process_new_client(void)
{
    int client_fd = 0;
    client_infos_len = sizeof(client_infos);

    if ((client_fd = accept(main_socket_fd, (struct sockaddr *)&client_infos, &client_infos_len)) == -1)
        throw AcceptException();

    if (fcntl(client_fd, F_SETFL, O_NONBLOCK) == -1)
    {
        close(client_fd);
        throw SocketCreationException();
    }

    if (clients_Pfds_counter < BACKLOG)
    {
        clients_Pfds[clients_Pfds_counter].fd = client_fd;
        clients_Pfds[clients_Pfds_counter].events = POLLIN | POLLHUP;
        clients_Pfds_counter++;
    }
    else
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
    std::cout << usersXinfos.at(client_fd) << std::endl;
}

void NetworkServer::process_existing_client(unsigned int &clients_Pfds_index, int sockclient_fd)
{
    // existing client no accept needed but has to recv()
    ssize_t bytes_readed = 0;
    char buffer[readsize];

    bytes_readed = recv(sockclient_fd, buffer, readsize - 1, 0);
    if (bytes_readed <= 0)
    {
        if (bytes_readed == 0)
        {
            disconnected_client(clients_Pfds_index, sockclient_fd);
            return;
        }
        else if (bytes_readed == -1)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                return;
            else
                throw RecvSyscallException();
        }
    }
    else
        buffer[bytes_readed] = '\0';
        
    // for testing, uncomment those two lines below : the first for debuging the second for sending the response
    // std::cout << "the size is: " << bytes_readed << " the value: " << buffer << std::endl;
    // send_response(sockclient_fd, "you are welcome\r\n");

    // for yassine this below is the function name to use
    // the arguments given are the buffer which is the bytes readed from the packet arrived (message)
    // could be not the whole message you must look for delimiter (\r\n) i think !
    // and the sockclient_fd is the file descriptor of the socket between client-server
    // parse_buffer(buffer, sockclient_fd);
}

void NetworkServer::disconnected_client(unsigned int &clients_Pfds_index, int sockclient_fd)
{
    // for yahya this below is the function name to use
    // the argument given is the file descriptor of the socket between client-server
    // remove_client(sockclient_fd);
    usersXinfos.erase(sockclient_fd);
    pending_writes.erase(sockclient_fd);
    close(sockclient_fd);
    for (unsigned int i = clients_Pfds_index; i + 1 < clients_Pfds_counter; i++)
        clients_Pfds[i] = clients_Pfds[i + 1];
    clients_Pfds_counter--;
    clients_Pfds_index--;
    memset(&clients_Pfds[clients_Pfds_counter], 0, sizeof(clients_Pfds[clients_Pfds_counter]));
    std::cout << "the client disconnected process succed" << std::endl;
}

void NetworkServer::flush_pending_writes(unsigned int &clients_Pfds_index, int sockclient_fd)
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
                clients_Pfds[clients_Pfds_index].events &= ~POLLOUT;
                return;
            }
            throw SendSyscallException();
        }
        if (bytes_sent == 0)
        {
            disconnected_client(clients_Pfds_index, sockclient_fd);
            return;
        }
        sent += static_cast<size_t>(bytes_sent);
    }

    if (sent == it->second.size())
    {
        pending_writes.erase(it);
        clients_Pfds[clients_Pfds_index].events &= ~POLLOUT; // buffer fully sent — disable POLLOUT exclude only POLLOUT
    }
    else
        it->second.erase(0, sent);
}

void NetworkServer::send_response(int sockclient_fd, std::string response)
{
    if (response.empty() || response.size() == 0)
        return;
    pending_writes[sockclient_fd] += response;
    for (unsigned int i = 0; i < clients_Pfds_counter; i++)
    {
        if (clients_Pfds[i].fd == sockclient_fd)
        {
            clients_Pfds[i].events |= POLLOUT;
            break;
        }
    }
}

void NetworkServer::check_revents(void)
{
    for (unsigned int i = 0; i < clients_Pfds_counter; i++)
    {
        try
        {
            if (clients_Pfds[i].revents & (POLLERR | POLLNVAL))
            {
                disconnected_client(i, clients_Pfds[i].fd);
                continue;
            }

            if (clients_Pfds[i].fd == main_socket_fd)
            {
                if (clients_Pfds[i].revents & POLLIN)
                    process_new_client();
                continue;
            }

            if (clients_Pfds[i].revents & (POLLIN | POLLHUP))
                process_existing_client(i, clients_Pfds[i].fd);

            if (clients_Pfds[i].revents & POLLOUT)
                flush_pending_writes(i, clients_Pfds[i].fd);
        }
        catch (const std::exception &e)
        {
            std::cerr << e.what() << '\n';
        }
    }
}

void NetworkServer::poll_clients(void)
{
    while (1)
    {
        // we gonna implement the poll and epoll
        if (poll(clients_Pfds, clients_Pfds_counter, -1) == -1) // wait forever until an event happens
            throw PollException();
        check_revents();
    }
}

NetworkServer::NetworkServer(char **argv)
{
    parse_input(argv);
    server_socket();
    poll_clients();
}
