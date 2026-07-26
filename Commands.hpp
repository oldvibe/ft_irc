#pragma once
#include <string>
#include <vector>
#include <map>

class Client;
class Channel;

typedef std::map<int, Client *> ClientMap;
typedef std::map<std::string, Channel *> ChannelMap;

void cmd_pass(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_nick(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_user(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_quit(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);

void cmd_join(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_part(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_topic(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_names(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);

void cmd_privmsg(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);

void cmd_kick(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_invite(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_mode(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
