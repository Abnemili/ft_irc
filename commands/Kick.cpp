#include "Commands.hpp"
#include "Replies.hpp"

void cmdKick(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.size() < 2)
	{
		s.sendNum(c, ERR_NEEDMOREPARAMS, "KICK :Not enough parameters!");
		return ;
	}
	std::string cl_name = param[1];
	Channel *chan = s.findChannel(param[0]);
	if (!chan)
	{
		s.sendNum(c, ERR_NOSUCHCHANNEL, param[0] + " :No such channel!");
		return ;
	}
	std::string ch_name = chan->getName();
	if (!chan->hasClient(c))
	{
		s.sendNum(c, ERR_NOTONCHANNEL, ch_name + " :You're not in that channel!");
		return ;
	}
	if (!chan->isOperator(c))
	{
		s.sendNum(c, ERR_CHANOPRIVSNEEDED, ch_name + " :You're not a channel operator!");
		return ;
	}
	Client *target = s.findByNick(cl_name);
	if (!target)
	{
		s.sendNum(c, ERR_NOSUCHNICK, cl_name + " :No such nick!");
		return ;
	}
	if (!chan->hasClient(target))
	{
		s.sendNum(c, ERR_USERNOTINCHANNEL, target->getNick() + " " + ch_name + " :They aren't on that channel!");
		return ;
	}
	std::string reason = c->getNick();
	if (param.size() > 2)
	{
		reason = param[2];
		for (size_t i = 3; i < param.size(); i++)
			reason += " " + param[i];
	}
	s.broadcastChannel(chan, ":" + c->getPrefix() + " KICK " + ch_name + " " + target->getNick() + " :" + reason + "\r\n");
	chan->removeClient(target);
	s.removeChannelIfEmpty(ch_name);
}