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
		s.sendNum(c, ERR_NEEDMOREPARAMS, "JOIN: Not enough parmeteres!");
		return ;
	}
	std::vector<std::string> channelName = ft_split(param[0]);
	std::vector<std::string> keys;
	if (param.size() > 1)
		keys = ft_split(param[1]);
	else
		keys = std::vector<std::string>();
	for (size_t i = 0; i < channelName.size(); i++)
	{
		std::string name = channelName[i];
		std::string key;
		if (i < keys.size())
			key = keys[i];
		else
			key = "";
		if (name.empty() || name[0] != '#')
		{
			s.sendNum(c, ERR_NOSUCHCHANNEL, name + ": Channel not found!");
			continue ;
		}
		Channel *chan = s.getOrCreateChannel(name);
		if (chan->hasClient(c))
			continue ;
		if (chan->isInviteOnly())
		{
			if (!chan->isInvited(c))
			{
				s.sendNum(c, ERR_INVITEONLYCHANNEL, name + ": this is an invite only channel!");
				continue ;
			}

		}
		if (!chan->getKey().empty() && chan->getKey() != key)
		{
			s.sendNum(c, ERR_BADCHANNELKEY, name + ": Missing or wrong key!");
			continue ;
		}
		if (chan->getLimit() > 0 && chan->clientCount() >= chan->getLimit())
		{
			s.sendNum(c, ERR_CHANNELISFULL, name + ": the channel is full!");
			continue ;
		}
		chan->addClient(c);
		chan->removeInvite(c);
		if (chan->clientCount() == 1)
			chan->addOperator(c);
		std::string msg = ":" + c->getPrefix() + " JOIN: " + name + "\r\n";
		s.broadcastChannel(chan, msg, c);
		s.sendRaw(c->getFd(), msg);
		std::string topic = chan->getTopic();
		if (!topic.empty())
		{
			s.sendNum(c, RPL_TOPIC, name + ": " +topic);
		}
		else
		{
			s.sendNum(c, RPL_NOTOPIC, name + ": No topic!");
		}
		s.sendNames(c, chan);
	}
}