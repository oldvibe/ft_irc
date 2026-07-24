#include "../inc/network-server.hpp"

void NetworkServer::SetServerInfosStruct(void)
{
    /* zero out struct in C++98-compatible way / the inisializer list not supported in C++98  */
    std::memset(&server_infos, 0, sizeof(server_infos));
    server_infos.sin_family = AF_INET;
    server_infos.sin_port = htons(port);
    /* use inet_addr (allowed) instead of inet_pton for compatibility */
    // server_infos.sin_addr.s_addr = inet_addr("193.168.100.39");
    // server_infos.sin_addr.s_addr = inet_addr("0.0.0.0");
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
