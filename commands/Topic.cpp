#include "Commands.hpp"
#include "Replies.hpp"

void cmdTopic(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.empty())
	{
		s.sendNum(c, ERR_NEEDMOREPARAMS, "TOPIC :Not enough parameters!");
		return ;
	}
	Channel *chan = s.findChannel(param[0]);
	if (!chan)
	{
		s.sendNum(c, ERR_NOSUCHCHANNEL, param[0] + " :Channel not found!");
		return ;
	}
	const std::string &ch_name = chan->getName();
	if (!chan->hasClient(c))
	{
		s.sendNum(c, ERR_NOTONCHANNEL, ch_name + " :You're not in that channel!");
		return ;
	}
	if (param.size() == 1)
	{
		std::string topic = chan->getTopic();
		if (topic.empty())
			s.sendNum(c, RPL_NOTOPIC, ch_name + " :No topic is set");
		else
			s.sendNum(c, RPL_TOPIC, ch_name + " :" + topic);
		return ;
	}
	if (chan->isTopicRestricted() && !chan->isOperator(c))
	{
		s.sendNum(c, ERR_CHANOPRIVSNEEDED, ch_name + " :You need to be an operator!");
		return ;
	}
	// A topic typed without the leading ':' arrives as several params, so keep
	// everything from param[1] on instead of dropping all but the first word.
	std::string topic = param[1];
	for (size_t i = 2; i < param.size(); i++)
		topic += " " + param[i];

	chan->setTopic(topic);
	s.broadcastChannel(chan, ":" + c->getPrefix() + " TOPIC " + ch_name + " :" + topic + "\r\n");
}
