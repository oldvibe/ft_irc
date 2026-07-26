#include "Commands.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include "Replies.hpp"
#include <sstream>
#include <algorithm>
#include <cctype>

static bool isValidNick(const std::string &nick)
{
	if (nick.empty() || nick.size() > 9)
		return false;
	if (!std::isalpha(nick[0]) && nick[0] != '_')
		return false;
	for (size_t i = 1; i < nick.size(); ++i)
		if (!std::isalnum(nick[i]) && nick[i] != '_' && nick[i] != '-')
			return false;
	return true;
}

static bool nickInUse(const std::string &nick, const ClientMap &clients, int excludeFd)
{
	for (ClientMap::const_iterator it = clients.begin(); it != clients.end(); ++it)
		if (it->first != excludeFd && it->second->getNick() == nick)
			return true;
	return false;
}

static Client *findClientByNick(const std::string &nick, const ClientMap &clients)
{
	for (ClientMap::const_iterator it = clients.begin(); it != clients.end(); ++it)
		if (it->second->getNick() == nick)
			return it->second;
	return NULL;
}

static std::string buildNamesList(const Channel &ch)
{
	std::string names;
	const std::map<int, Client *> &members = ch.getMembers();
	for (std::map<int, Client *>::const_iterator it = members.begin(); it != members.end(); ++it)
	{
		if (!names.empty())
			names += ' ';
		if (ch.isOperator(it->first))
			names += '@';
		names += it->second->getNick();
	}
	return names;
}

static void sendWelcome(Client &client, const std::string &server)
{
	client.sendMsg(Reply::welcome(server, client.getNick(), client.getPrefix()));
	client.sendMsg(Reply::yourHost(server, client.getNick()));
	client.sendMsg(Reply::created(server, client.getNick()));
	client.sendMsg(Reply::myInfo(server, client.getNick()));
	client.sendMsg(Reply::noMotd(server, client.getNick()));
}

void cmd_pass(Client &client, const std::vector<std::string> &args,
			  ClientMap &, ChannelMap &,
			  const std::string &server, const std::string &password)
{
	if (client.isRegistered())
	{
		client.sendMsg(Reply::alreadyRegistered(server, client.getNick()));
		return;
	}
	if (args.empty())
	{
		client.sendMsg(Reply::needMoreParams(server, "*", "PASS"));
		return;
	}
	client.setPassOk(args[0] == password);
	if (!client.hasPassOk())
		client.sendMsg(Reply::passwdMismatch(server, "*"));
}

void cmd_nick(Client &client, const std::vector<std::string> &args,
			  ClientMap &clients, ChannelMap &,
			  const std::string &server, const std::string &)
{
	if (!client.hasPassOk())
	{
		client.sendMsg(Reply::passwdMismatch(server, "*"));
		return;
	}
	if (args.empty())
	{
		client.sendMsg(Reply::needMoreParams(server, "*", "NICK"));
		return;
	}
	const std::string &newNick = args[0];
	if (newNick.empty() || !isValidNick(newNick))
	{
		client.sendMsg(Reply::erroneousNickname(server, newNick));
		return;
	}
	if (nickInUse(newNick, clients, client.getFd()))
	{
		client.sendMsg(Reply::nicknameInUse(server, newNick));
		return;
	}

	bool wasRegistered = client.isRegistered();

	if (wasRegistered)
	{
		std::string msg = ":" + client.getPrefix() + " NICK :" + newNick;
		const std::vector<Channel *> &chans = client.getChannels();
		for (size_t i = 0; i < chans.size(); ++i)
			chans[i]->broadcast(msg, -1);
	}
	client.setNick(newNick);

	if (!wasRegistered && client.isRegistered())
		sendWelcome(client, server);
}

void cmd_user(Client &client, const std::vector<std::string> &args,
			  ClientMap &, ChannelMap &,
			  const std::string &server, const std::string &)
{
	if (client.hasUser())
	{
		client.sendMsg(Reply::alreadyRegistered(server, client.getNick()));
		return;
	}
	if (!client.hasPassOk())
	{
		client.sendMsg(Reply::passwdMismatch(server, "*"));
		return;
	}

	if (args.size() < 4)
	{
		client.sendMsg(Reply::needMoreParams(server, client.getNick(), "USER"));
		return;
	}
	client.setUser(args[0]);
	client.setRealname(args[3]);

	if (client.isRegistered())
		sendWelcome(client, server);
}

void cmd_quit(Client &client, const std::vector<std::string> &args,
			  ClientMap &, ChannelMap &channels,
			  const std::string &, const std::string &)
{
	std::string reason = args.empty() ? "Client quit" : args[0];
	std::string msg = ":" + client.getPrefix() + " QUIT :" + reason;

	const std::vector<Channel *> chans = client.getChannels();
	for (size_t i = 0; i < chans.size(); ++i)
	{
		chans[i]->broadcast(msg, client.getFd());
		chans[i]->removeMember(&client);
		client.leaveChannel(chans[i]);
		if (chans[i]->isEmpty())
		{
			channels.erase(chans[i]->getName());
			delete chans[i];
		}
	}

	client.sendMsg("ERROR :Closing Link: " + client.getPrefix() + " (Quit: " + reason + ")");

	client.markForDisconnect();
}

void cmd_join(Client &client, const std::vector<std::string> &args,
			  ClientMap &, ChannelMap &channels,
			  const std::string &server, const std::string &)
{
	if (!client.isRegistered())
	{
		client.sendMsg(Reply::notRegistered(server, client.getNick()));
		return;
	}
	if (args.empty())
	{
		client.sendMsg(Reply::needMoreParams(server, client.getNick(), "JOIN"));
		return;
	}

	std::vector<std::string> chanNames, keys;
	{
		std::istringstream ss(args[0]);
		std::string tok;
		while (std::getline(ss, tok, ','))
			chanNames.push_back(tok);
	}
	if (args.size() > 1)
	{
		std::istringstream ss(args[1]);
		std::string tok;
		while (std::getline(ss, tok, ','))
			keys.push_back(tok);
	}

	for (size_t i = 0; i < chanNames.size(); ++i)
	{
		const std::string &chanName = chanNames[i];
		std::string key = (i < keys.size()) ? keys[i] : "";

		if (chanName.empty() || chanName[0] != '#')
		{
			client.sendMsg(Reply::noSuchChannel(server, client.getNick(), chanName));
			continue;
		}

		Channel *chan = NULL;
		ChannelMap::iterator it = channels.find(chanName);
		if (it == channels.end())
		{
			if (!key.empty())
			{
				client.sendMsg(Reply::badChannelKey(server, client.getNick(), chanName));
				continue;
			}
			chan = new Channel(chanName);
			channels[chanName] = chan;
		}
		else
		{
			chan = it->second;
		}

		if (chan->hasMember(client.getFd()))
			continue;

		if (chan->isInviteOnly() && !chan->isInvited(client.getFd()))
		{
			client.sendMsg(Reply::inviteOnlyChan(server, client.getNick(), chanName));
			continue;
		}
		if (chan->hasKey() && chan->getKey() != key)
		{
			client.sendMsg(Reply::badChannelKey(server, client.getNick(), chanName));
			continue;
		}
		if (chan->hasLimit() && chan->memberCount() >= chan->getLimit())
		{
			client.sendMsg(Reply::channelIsFull(server, client.getNick(), chanName));
			continue;
		}

		chan->addMember(&client);
		client.joinChannel(chan);

		if (chan->memberCount() == 1)
			chan->addOperator(client.getFd());

		std::string joinMsg = ":" + client.getPrefix() + " JOIN :" + chanName;
		chan->broadcast(joinMsg, -1);

		if (chan->getTopic().empty())
			client.sendMsg(Reply::noTopic(server, client.getNick(), chanName));
		else
			client.sendMsg(Reply::topic(server, client.getNick(), chanName, chan->getTopic()));

		client.sendMsg(Reply::namReply(server, client.getNick(), chanName, buildNamesList(*chan)));
		client.sendMsg(Reply::endOfNames(server, client.getNick(), chanName));
	}
}

void cmd_part(Client &client, const std::vector<std::string> &args,
			  ClientMap &, ChannelMap &channels,
			  const std::string &server, const std::string &)
{
	if (!client.isRegistered())
	{
		client.sendMsg(Reply::notRegistered(server, client.getNick()));
		return;
	}
	if (args.empty())
	{
		client.sendMsg(Reply::needMoreParams(server, client.getNick(), "PART"));
		return;
	}
	std::string reason = (args.size() > 1) ? args[1] : client.getNick();
	std::string partMsg = ":" + client.getPrefix() + " PART " + args[0] + " :" + reason;

	ChannelMap::iterator it = channels.find(args[0]);
	if (it == channels.end())
	{
		client.sendMsg(Reply::noSuchChannel(server, client.getNick(), args[0]));
		return;
	}
	Channel *chan = it->second;
	if (!chan->hasMember(client.getFd()))
	{
		client.sendMsg(Reply::notOnChannel(server, client.getNick(), args[0]));
		return;
	}
	chan->broadcast(partMsg, -1);
	chan->removeMember(&client);
	client.leaveChannel(chan);

	if (chan->isEmpty())
	{
		channels.erase(it);
		delete chan;
	}
}

void cmd_topic(Client &client, const std::vector<std::string> &args,
			   ClientMap &, ChannelMap &channels,
			   const std::string &server, const std::string &)
{
	if (!client.isRegistered())
	{
		client.sendMsg(Reply::notRegistered(server, client.getNick()));
		return;
	}
	if (args.empty())
	{
		client.sendMsg(Reply::needMoreParams(server, client.getNick(), "TOPIC"));
		return;
	}
	ChannelMap::iterator it = channels.find(args[0]);
	if (it == channels.end())
	{
		client.sendMsg(Reply::noSuchChannel(server, client.getNick(), args[0]));
		return;
	}
	Channel *chan = it->second;
	if (!chan->hasMember(client.getFd()))
	{
		client.sendMsg(Reply::notOnChannel(server, client.getNick(), args[0]));
		return;
	}

	if (args.size() == 1)
	{
		if (chan->getTopic().empty())
			client.sendMsg(Reply::noTopic(server, client.getNick(), args[0]));
		else
			client.sendMsg(Reply::topic(server, client.getNick(), args[0], chan->getTopic()));
		return;
	}

	if (chan->isTopicLocked() && !chan->isOperator(client.getFd()))
	{
		client.sendMsg(Reply::chanOpPrivsNeeded(server, client.getNick(), args[0]));
		return;
	}
	chan->setTopic(args[1]);
	std::string msg = ":" + client.getPrefix() + " TOPIC " + args[0] + " :" + args[1];
	chan->broadcast(msg, -1);
}

void cmd_names(Client &client, const std::vector<std::string> &args,
			   ClientMap &, ChannelMap &channels,
			   const std::string &server, const std::string &)
{
	if (!client.isRegistered())
	{
		client.sendMsg(Reply::notRegistered(server, client.getNick()));
		return;
	}
	if (args.empty())
		return;

	ChannelMap::iterator it = channels.find(args[0]);
	if (it == channels.end())
	{
		client.sendMsg(Reply::endOfNames(server, client.getNick(), args[0]));
		return;
	}
	client.sendMsg(Reply::namReply(server, client.getNick(), args[0], buildNamesList(*it->second)));
	client.sendMsg(Reply::endOfNames(server, client.getNick(), args[0]));
}

void cmd_privmsg(Client &client, const std::vector<std::string> &args,
				 ClientMap &clients, ChannelMap &channels,
				 const std::string &server, const std::string &)
{
	if (!client.isRegistered())
	{
		client.sendMsg(Reply::notRegistered(server, client.getNick()));
		return;
	}
	if (args.empty())
	{
		client.sendMsg(Reply::noRecipient(server, client.getNick()));
		return;
	}
	if (args.size() < 2)
	{
		client.sendMsg(Reply::noTextToSend(server, client.getNick()));
		return;
	}
	const std::string &target = args[0];
	const std::string &text = args[1];
	std::string msg = ":" + client.getPrefix() + " PRIVMSG " + target + " :" + text;

	if (target[0] == '#')
	{
		ChannelMap::iterator it = channels.find(target);
		if (it == channels.end())
		{
			client.sendMsg(Reply::noSuchChannel(server, client.getNick(), target));
			return;
		}
		if (!it->second->hasMember(client.getFd()))
		{
			client.sendMsg(Reply::cannotSendToChan(server, client.getNick(), target));
			return;
		}
		it->second->broadcast(msg, client.getFd());
	}
	else
	{
		Client *dest = findClientByNick(target, clients);
		if (!dest)
		{
			client.sendMsg(Reply::noSuchNick(server, client.getNick(), target));
			return;
		}
		dest->sendMsg(msg);
	}
}

void cmd_kick(Client &client, const std::vector<std::string> &args,
			  ClientMap &, ChannelMap &channels,
			  const std::string &server, const std::string &)
{
	if (!client.isRegistered())
	{
		client.sendMsg(Reply::notRegistered(server, client.getNick()));
		return;
	}

	if (args.size() < 2)
	{
		client.sendMsg(Reply::needMoreParams(server, client.getNick(), "KICK"));
		return;
	}
	ChannelMap::iterator it = channels.find(args[0]);
	if (it == channels.end())
	{
		client.sendMsg(Reply::noSuchChannel(server, client.getNick(), args[0]));
		return;
	}
	Channel *chan = it->second;
	if (!chan->hasMember(client.getFd()))
	{
		client.sendMsg(Reply::notOnChannel(server, client.getNick(), args[0]));
		return;
	}
	if (!chan->isOperator(client.getFd()))
	{
		client.sendMsg(Reply::chanOpPrivsNeeded(server, client.getNick(), args[0]));
		return;
	}
	Client *target = chan->getMemberByNick(args[1]);
	if (!target)
	{
		client.sendMsg(Reply::userNotInChannel(server, client.getNick(), args[1], args[0]));
		return;
	}
	std::string reason = (args.size() > 2) ? args[2] : client.getNick();
	std::string msg = ":" + client.getPrefix() + " KICK " + args[0] + " " + args[1] + " :" + reason;
	chan->broadcast(msg, -1);

	chan->removeMember(target);
	target->leaveChannel(chan);

	if (chan->isEmpty())
	{
		channels.erase(it);
		delete chan;
	}
}

void cmd_invite(Client &client, const std::vector<std::string> &args,
				ClientMap &clients, ChannelMap &channels,
				const std::string &server, const std::string &)
{
	if (!client.isRegistered())
	{
		client.sendMsg(Reply::notRegistered(server, client.getNick()));
		return;
	}
	if (args.size() < 2)
	{
		client.sendMsg(Reply::needMoreParams(server, client.getNick(), "INVITE"));
		return;
	}
	ChannelMap::iterator chanIt = channels.find(args[1]);
	if (chanIt == channels.end())
	{
		client.sendMsg(Reply::noSuchChannel(server, client.getNick(), args[1]));
		return;
	}
	Channel *chan = chanIt->second;
	if (!chan->hasMember(client.getFd()))
	{
		client.sendMsg(Reply::notOnChannel(server, client.getNick(), args[1]));
		return;
	}

	if (!chan->isOperator(client.getFd()))
	{
		client.sendMsg(Reply::chanOpPrivsNeeded(server, client.getNick(), args[1]));
		return;
	}
	Client *target = findClientByNick(args[0], clients);
	if (!target)
	{
		client.sendMsg(Reply::noSuchNick(server, client.getNick(), args[0]));
		return;
	}
	if (chan->hasMember(target->getFd()))
	{
		client.sendMsg(Reply::userOnChannel(server, client.getNick(), args[1]));
		return;
	}
	chan->addInvited(target->getFd());
	client.sendMsg(Reply::inviting(server, client.getNick(), args[0], args[1]));
	target->sendMsg(":" + client.getPrefix() + " INVITE " + args[0] + " :" + args[1]);
}

void cmd_mode(Client &client, const std::vector<std::string> &args,
			  ClientMap &clients, ChannelMap &channels,
			  const std::string &server, const std::string &)
{
	if (!client.isRegistered())
	{
		client.sendMsg(Reply::notRegistered(server, client.getNick()));
		return;
	}
	if (args.empty())
	{
		client.sendMsg(Reply::needMoreParams(server, client.getNick(), "MODE"));
		return;
	}

	ChannelMap::iterator chanIt = channels.find(args[0]);
	if (chanIt == channels.end())
	{
		client.sendMsg(Reply::noSuchChannel(server, client.getNick(), args[0]));
		return;
	}
	Channel *chan = chanIt->second;

	if (!chan->hasMember(client.getFd()))
	{
		client.sendMsg(Reply::notOnChannel(server, client.getNick(), args[0]));
		return;
	}

	if (args.size() == 1)
	{

		std::string modeStr = chan->getModeString();
		client.sendMsg(":" + server + " 324 " + client.getNick() + " " + args[0] + " " + modeStr);
		return;
	}

	if (!chan->isOperator(client.getFd()))
	{
		client.sendMsg(Reply::chanOpPrivsNeeded(server, client.getNick(), args[0]));
		return;
	}

	const std::string &modeStr = args[1];
	bool adding = true;
	size_t paramIdx = 2;

	std::string appliedModes;
	std::string appliedParams;

	for (size_t i = 0; i < modeStr.size(); ++i)
	{
		char c = modeStr[i];
		if (c == '+')
		{
			adding = true;
			appliedModes += '+';
			continue;
		}
		if (c == '-')
		{
			adding = false;
			appliedModes += '-';
			continue;
		}

		switch (c)
		{
		case 'i':
			chan->setInviteOnly(adding);
			appliedModes += 'i';
			break;

		case 't':
			chan->setTopicLocked(adding);
			appliedModes += 't';
			break;

		case 'k':
			if (adding)
			{
				if (paramIdx >= args.size())
				{
					client.sendMsg(Reply::needMoreParams(server, client.getNick(), "MODE +k"));
					break;
				}
				chan->setKey(args[paramIdx]);
				appliedModes += 'k';
				appliedParams += " " + args[paramIdx];
				++paramIdx;
			}
			else
			{
				chan->unsetKey();
				appliedModes += 'k';
				appliedParams += " *";
			}
			break;

		case 'o':
			if (paramIdx >= args.size())
			{
				client.sendMsg(Reply::needMoreParams(server, client.getNick(), "MODE +o"));
				break;
			}
			{
				Client *target = chan->getMemberByNick(args[paramIdx]);
				if (!target)
				{
					client.sendMsg(Reply::userNotInChannel(server, client.getNick(), args[paramIdx], args[0]));
					++paramIdx;
					break;
				}
				if (adding)
					chan->addOperator(target->getFd());
				else
					chan->removeOperator(target->getFd());
				appliedModes += 'o';
				appliedParams += " " + args[paramIdx];
				++paramIdx;
			}
			break;

		case 'l':
			if (adding)
			{
				if (paramIdx >= args.size())
				{
					client.sendMsg(Reply::needMoreParams(server, client.getNick(), "MODE +l"));
					break;
				}
				std::istringstream ss(args[paramIdx]);
				size_t lim = 0;
				ss >> lim;
				if (lim == 0)
					break;
				chan->setLimit(lim);
				appliedModes += 'l';
				appliedParams += " " + args[paramIdx];
				++paramIdx;
			}
			else
			{
				chan->unsetLimit();
				appliedModes += 'l';
			}
			break;

		default:
			client.sendMsg(Reply::unknownMode(server, client.getNick(), c));
			break;
		}
	}

	if (appliedModes.size() > 1)
	{
		std::string modeMsg = ":" + client.getPrefix() + " MODE " + args[0] + " " + appliedModes + appliedParams;
		chan->broadcast(modeMsg, -1);
	}
	(void)clients;
}