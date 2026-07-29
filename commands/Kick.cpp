#include "Commands.hpp"
#include "Replies.hpp"

void cmdKick(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.size() < 2)
	{
		s.sendNum(c, ERR_NEEDMOREPARAMS, "KICK: not enough parameters!");
		return ;
	}
	std::string ch_name = param[0];
	std::string cl_name = param[1];
	Channel *chan = s.findChannel(ch_name);
	if (!chan)
	{
		s.sendNum(c, ERR_NOSUCHCHANNEL, ch_name + ": Channel not found!");
		return ;
	}
	if (!chan->hasClient(c))
	{
		s.sendNum(c, ERR_NOTONCHANNEL, ch_name + ": you're not in channel!");
		return ;
	}
	if (!chan->isOperator(c))
	{
		s.sendNum(c, ERR_CHANOPRIVSNEEDED, ch_name + ": you're not an operator!");
		return ;
	}
	Client *target = s.findByNick(cl_name);
	if (!target)
	{
		s.sendNum(c, ERR_NOSUCHNICK, ch_name + ": client not found!");
		return ;
	}
	if (!chan->hasClient(target))
	{
		s.sendNum(c, ERR_USERNOTINCHANNEL, ch_name + ": user not in channel!");
		return ;
	}
	std::string msg;
	if (param.size() > 2)
		msg = ":" + c->getPrefix() + " KICK " + ch_name + " " + target->getNick() + " :" + param[2] + "\r\n";
	else
		msg = ":" + c->getPrefix() + " KICK " + ch_name + " " + target->getNick() + " :" + c->getNick() + "\r\n";
	s.broadcastChannel(chan, msg);
	chan->removeClient(target);
	// Same as PART: an emptied channel must not keep its modes alive.
	s.removeChannelIfEmpty(ch_name);
}