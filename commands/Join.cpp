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

void cmdJoin(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.empty())
	{
		s.sendNum(c, ERR_NEEDMOREPARAMS, "JOIN :Not enough parameters!");
		return ;
	}
	std::vector<std::string> channelName = ft_split(param[0]);
	std::vector<std::string> keys;
	if (param.size() > 1)
		keys = ft_split(param[1]);
	for (size_t i = 0; i < channelName.size(); i++)
	{
		std::string name = channelName[i];
		std::string key;
		if (i < keys.size())
			key = keys[i];
		if (name.empty() || (name[0] != '#' && name[0] != '&'))
		{
			s.sendNum(c, ERR_NOSUCHCHANNEL, name + " :No such channel!");
			continue ;
		}
		// Look up first: creating up front would leave a stray empty channel
		// behind whenever one of the checks below rejects the join.
		Channel *chan = s.findChannel(name);
		if (!chan)
			chan = s.getOrCreateChannel(name);
		else
		{
			if (chan->hasClient(c))
				continue ;
			if (chan->isInviteOnly() && !chan->isInvited(c))
			{
				s.sendNum(c, ERR_INVITEONLYCHANNEL, chan->getName() + " :This is an invite only channel!");
				continue ;
			}
			if (!chan->getKey().empty() && chan->getKey() != key)
			{
				s.sendNum(c, ERR_BADCHANNELKEY, chan->getName() + " :Missing or wrong key!");
				continue ;
			}
			if (chan->getLimit() > 0 && chan->clientCount() >= chan->getLimit())
			{
				s.sendNum(c, ERR_CHANNELISFULL, chan->getName() + " :The channel is full!");
				continue ;
			}
		}
		chan->addClient(c);
		chan->removeInvite(c);
		if (chan->clientCount() == 1)
			chan->addOperator(c);

		const std::string &shown = chan->getName();
		s.broadcastChannel(chan, ":" + c->getPrefix() + " JOIN " + shown + "\r\n");
		if (!chan->getTopic().empty())
			s.sendNum(c, RPL_TOPIC, shown + " :" + chan->getTopic());
		s.sendNames(c, chan);
	}
}
