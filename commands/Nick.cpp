#include "Commands.hpp"
#include "Replies.hpp"
#include <cctype>

static bool isSpecial(char ch)
{
	return (ch == '[' || ch == ']' || ch == '\\' || ch == '`'
	     || ch == '_' || ch == '^'  || ch == '{'  || ch == '|' || ch == '}');
}

static bool isValidNick(const std::string &nick)
{
	if (nick.empty() || nick.size() > 9)
		return (false);
	if (!std::isalpha(static_cast<unsigned char>(nick[0])) && !isSpecial(nick[0]))
		return (false);
	for (size_t i = 1; i < nick.size(); i++)
	{
		if (std::isalnum(static_cast<unsigned char>(nick[i])) || isSpecial(nick[i]) || nick[i] == '-')
			continue ;
		return (false);
	}
	return (true);
}

void cmdNick(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.empty())
	{
		s.sendNum(c, ERR_NONICKNAMEGIVEN, ":No nickname given!");
		return ;
	}
	std::string nick = param[0];
	if (!isValidNick(nick))
	{
		s.sendNum(c, ERR_ERRONEOUS_NICKNAME, nick + " :Erroneous nickname!");
		return ;
	}
	Client *owner = s.findByNick(nick);
	if (owner != NULL && owner != c)
	{
		s.sendNum(c, ERR_NICKNAMEINUSE, nick + " :Nickname is already in use!");
		return ;
	}
	std::string old_prefix = c->getPrefix();
	c->setNick(nick);
	if (!c->isRegistered())
	{
		s.tryRegister(c);
		return ;
	}

	std::string msg = ":" + old_prefix + " NICK " + nick + "\r\n";
	std::set<int> notified;
	std::vector<Channel *> channels = s.clientChannels(c);
	for (size_t i = 0; i < channels.size(); i++)
	{
		const std::set<Client *> &members = channels[i]->getClients();
		for (std::set<Client *>::const_iterator it = members.begin(); it != members.end(); ++it)
		{
			if (notified.insert((*it)->getFd()).second)
				s.sendRaw((*it)->getFd(), msg);
		}
	}
	if (notified.find(c->getFd()) == notified.end())
		s.sendRaw(c->getFd(), msg);
}
