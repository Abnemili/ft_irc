#include "Commands.hpp"
#include "Replies.hpp"

void cmdNick(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.empty())
	{
		s.sendNum(c, ERR_NONICKNAMEGIVEN, ": Missing nickname!");
		return ;
	}
	std::string nick = param[0];
	if (nick.empty() || nick.size() > 9)
	{
		s.sendNum(c, ERR_ERRONEOUS_NICKNAME, nick + "Invalid nickname!");
		return ;
	}
	if (c != s.findByNick(nick) && s.findByNick(nick) != NULL)
	{
		s.sendNum(c, ERR_NICKNAMEINUSE, "* " + nick + ": Used nickname!");
		return ;
	}
	std::string old_prefix = c->getPrefix();
	c->setNick(nick);
	if (!c->isRegistered())
		s.tryRegister(c);
	else
	{
		std::string msg = ":" + old_prefix + " NICK: " + nick + "\r\n";
		std::set<int> notified;
		std::vector<Channel *> channels = s.clientChannels(c);
		for (size_t i = 0; i < channels.size(); i++)
		{
			const std::set<Client*> &clients = channels[i]->getClients();
			for (std::set<Client*>::iterator it = clients.begin(); it != clients.end(); i++)
			{
				if (notified.insert((*it)->getFd()).second)
					s.sendRaw((*it)->getFd(), msg);
			}
		}
		if (notified.find(c->getFd()) == notified.end())
			s.sendRaw(c->getFd(), msg);
	}
}