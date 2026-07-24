#include "inc/network-server.hpp"

int main(int ac, char **argv)
{
    try
    {
        if (ac != 3)
            throw NetworkServer::ArgumentNumberException();
        NetworkServer server(argv);
        server.run();
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
