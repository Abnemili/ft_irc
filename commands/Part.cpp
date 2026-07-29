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
		s.sendNum(c, ERR_NEEDMOREPARAMS, "PART: Not enough parameters!");
		return ;
	}
	std::vector<std::string> channelsNames = ft_split(param[0]);
	for (size_t i = 0; i < channelsNames.size(); i++)
	{
		Channel *chan = s.findChannel(channelsNames[i]);
		if (!chan)
		{
			s.sendNum(c, ERR_NOSUCHCHANNEL, channelsNames[i] + ": Channel not found!");
			continue ;
		}
		if (!chan->hasClient(c))
		{
			s.sendNum(c, ERR_NOTONCHANNEL, channelsNames[i] + ": You're not in channel!");
			continue ;
		}
		std::string msg;
		if (param.size() > 1)
			msg = ":" + c->getPrefix() + " PART " + channelsNames[i] + " :" + param[1] + "\r\n";
		else
			msg = ":" + c->getPrefix() + " PART " + channelsNames[i] + " :" + c->getNick() + "\r\n";
		s.sendRaw(c->getFd(), msg);
		s.broadcastChannel(chan, msg, c);
		chan->removeClient(c);
		// Drop the channel once the last member leaves, otherwise its modes
		// (+k, +i, +l) survive and lock out the next person who joins.
		s.removeChannelIfEmpty(channelsNames[i]);
	}
}