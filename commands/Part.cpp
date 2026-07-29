#include "Commands.hpp"
#include "Replies.hpp"

static std::vector<std::string> ft_split(std::string arg)
{
	std::vector<std::string> splitted;
	std::string current;

	for (size_t i = 0; i < arg.size(); i++)
	{
		if (arg[i] == ',')
		{
			splitted.push_back(current);
			current.clear();
		}
		else
			current += arg[i];
	}
	if (!current.empty())
		splitted.push_back(current);
	return (splitted);
}

void cmdPart(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.empty())
	{
		s.sendNum(c, ERR_NEEDMOREPARAMS, "PART :Not enough parameters!");
		return ;
	}
	std::vector<std::string> channelsNames = ft_split(param[0]);
	for (size_t i = 0; i < channelsNames.size(); i++)
	{
		Channel *chan = s.findChannel(channelsNames[i]);
		if (!chan)
		{
			s.sendNum(c, ERR_NOSUCHCHANNEL, channelsNames[i] + " :No such channel!");
			continue ;
		}
		if (!chan->hasClient(c))
		{
			s.sendNum(c, ERR_NOTONCHANNEL, chan->getName() + " :You're not in that channel!");
			continue ;
		}
		std::string reason = c->getNick();
		if (param.size() > 1)
		{
			reason = param[1];
			for (size_t j = 2; j < param.size(); j++)
				reason += " " + param[j];
		}
		std::string name = chan->getName();
		s.broadcastChannel(chan, ":" + c->getPrefix() + " PART " + name + " :" + reason + "\r\n");
		chan->removeClient(c);
		s.removeChannelIfEmpty(name);   // otherwise the channel keeps its modes forever
	}
}