#include "Commands.hpp"
#include "Replies.hpp"

void cmdTopic(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.empty())
	{
		s.sendNum(c, ERR_NEEDMOREPARAMS, "TOPIC: Not enough parameters!");
		return ;
	}
	std::string ch_name = param[0];
	Channel *chan = s.findChannel(ch_name);
	if (!chan)
	{
		s.sendNum(c, ERR_NOSUCHCHANNEL, ch_name + " : Channel not found!");
		return ;
	}
	if (!chan->hasClient(c))
	{
		s.sendNum(c, ERR_NOTONCHANNEL, ch_name + " : you're not in channel!");
		return ;
	}
	if (param.size() == 1)
	{
		std::string topic = chan->getTopic();
		if (topic.empty())
		{
			s.sendNum(c, RPL_NOTOPIC, ch_name + " :there is no topic");
			return ;
		}
		else
		{
			s.sendNum(c, RPL_TOPIC, ch_name + " :" + topic);
			return ;
		}
	}
	if (param.size() >= 2)
	{
		if (chan->isTopicRestricted() && !chan->isOperator(c))
		{
			s.sendNum(c, ERR_CHANOPRIVSNEEDED, ch_name + " :need to be an operator!");
			return ;
		}
		chan->setTopic(param[1]);
		std::string msg = ":" + c->getPrefix() + " TOPIC " + ch_name + " :" + param[1] + "\r\n";
		s.broadcastChannel(chan, msg);
	}
}