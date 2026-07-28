#include "inc/network-server.hpp"

#include <exception>
#include <iostream>

int main(int ac, char **argv)
{
    try
    {
        if (ac != 3)
            throw NetworkServer::ArgumentNumberException();

        signal_setup();
        NetworkServer Server(argv);
        Server.server_socket();
        Server.poll_clients();
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
