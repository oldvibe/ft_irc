#include "../inc/network-server.hpp"

int NetworkServer::GetPort(void) const
{
    return _port;
}

std::string NetworkServer::GetPassword(void) const
{
    return _password;
}
