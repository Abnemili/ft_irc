#include "Commands.hpp"
#include "Replies.hpp"
#include <iostream>

void cmdPrivmsg(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.size() < 2)
	{
		s.sendNum(c, ERR_NEEDMOREPARAMS, "PRIVMSG: Not enough parameters!");
		return ;
	}
	std::string msg = ":" + c->getPrefix() + " PRIVMSG " + param[0] + " :" + param[1] + "\r\n";
	std::string recv = param[0];
	if (recv[0] == '#' || recv[0] == '&')
	{
		Channel *chan = s.findChannel(recv);
		if (!chan)
		{
			s.sendNum(c, ERR_NOSUCHCHANNEL, recv + ": Channel not found!");
			return ;
		}
		if (!chan->hasClient(c))
		{
			s.sendNum(c, ERR_CANNOTSENDTOCHAN, recv + ": can't send in this channel!");
			return ;
		}
		s.broadcastChannel(chan, msg, c);
	}
	else
	{
		Client *target = s.findByNick(recv);
		if (!target)
		{
			s.sendNum(c, ERR_NOSUCHNICK, recv + ": Client not found!");
			return ;
		}
		s.sendRaw(target->getFd(), msg);
	}
}