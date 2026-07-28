#include "../inc/network-server.hpp"

#include <cstring>

void NetworkServer::SetServerInfosStruct(void)
{
    std::memset(&server_infos, 0, sizeof(server_infos));
    server_infos.sin_family = AF_INET;
    server_infos.sin_port = htons(port);
    server_infos.sin_addr.s_addr = htonl(INADDR_ANY);
    server_infos_len = sizeof(server_infos);
}

int NetworkServer::GetPort(void) const
{
    return port;
}

std::string NetworkServer::GetPassword(void) const
{
    return password;
}

void NetworkServer::get_stopsignal(int value)
{
    stop_signal = value;
}
