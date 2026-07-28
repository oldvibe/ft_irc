#ifndef COMMANDEXECUTOR_HPP
#define COMMANDEXECUTOR_HPP
#include <string>
#include <vector>
#include <map>

class Client;
class Channel;

// These functions are the handlers Person 2's dispatcher calls.
// They receive the acting client, the parsed arguments, and references
// to the server's state maps so they can read/write global state.
//
// Signature convention:
//   void cmd_XXX(Client &client,
//                const std::vector<std::string> &args,
//                std::map<int, Client *>      &clients,
//                std::map<std::string, Channel *> &channels,
//                const std::string &serverName,
//                const std::string &serverPassword);

typedef std::map<int, Client *> ClientMap;
typedef std::map<std::string, Channel *> ChannelMap;

// ── Connection ────────────────────────────────────────────────────────
void cmd_pass(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_nick(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_user(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_quit(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);

// ── Channels ──────────────────────────────────────────────────────────
void cmd_join(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_part(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_topic(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_names(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);

// ── Messages ──────────────────────────────────────────────────────────
void cmd_privmsg(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);

// ── Operator actions ──────────────────────────────────────────────────
void cmd_kick(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_invite(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);
void cmd_mode(Client &, const std::vector<std::string> &, ClientMap &, ChannelMap &, const std::string &, const std::string &);

#endif
