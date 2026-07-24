#include "inc/network-server.hpp"

int main(int ac, char **argv)
{
    signal_setup();
    try
    {
        if (ac != 3)
            throw NetworkServer::ArgumentNumberException();
        NetworkServer Server(argv);
        Server.server_socket();
        Server.poll_clients();
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}