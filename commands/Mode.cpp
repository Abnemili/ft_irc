#include "Commands.hpp"
#include "Replies.hpp"
#include <sstream>

void cmdMode(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.empty())
	{
		s.sendNum(c, ERR_NEEDMOREPARAMS, "MODE: not enough parameters!");
		return ;
	}
	std::string ch_name = param[0];
	if (ch_name[0] != '#' && ch_name[0] != '&')
		return ;
	Channel *chan = s.findChannel(ch_name);
	if (!chan)
	{
		s.sendNum(c, ERR_NOSUCHCHANNEL, param[0] + ":No such channel");
		return ;
	}
	if (param.size() == 1)
	{
		std::string flags = "+";
		if (!chan->getKey().empty())
			flags.append("k");
		if (chan->getLimit() != 0)
			flags.append("l");
		if (chan->isTopicRestricted())
			flags.append("t");
		if (chan->isInviteOnly())
			flags.append("i");
		s.sendRaw(c->getFd(), ":ircserv 324 " + c->getNick() + " " + ch_name + " " + flags + "\r\n");
		return ;
	}
	if (!chan->hasClient(c))
	{
		s.sendNum(c, ERR_NOTONCHANNEL, "not in channel!");
		return ;
	}
	if (!chan->isOperator(c))
	{
		s.sendNum(c, ERR_CHANOPRIVSNEEDED, param[0] + ":Need operator privileges");
		return ;
	}
	std::string mode = param[1];
	size_t indx = 2;
	bool adding = true;
	std::string mods;
	std::string args;
	for (size_t i = 0; i < mode.size(); i++)
	{
		if (mode[i] == '-')
		{
			adding = false;
			mods += mode[i];
			continue;
		}
		if (mode[i] == '+')
		{
			adding = true;
			mods += mode[i];
			continue ;
		}
		switch (mode[i])
		{
			case ('i') :
				chan->setInviteOnly(adding);
				mods += mode[i];
				break ;
			case ('t') :
				chan->setTopicRestricted(adding);
				mods += mode[i];
				break ;
			case ('k') :
				if (adding && indx < param.size())
				{
					chan->setKey(param[indx]);
					args += " " +param[indx];
					indx++;
				}
				else if (!adding)
					chan->setKey("");
				mods += mode[i];
				break ;
			case ('l') :
				if (adding && indx < param.size())
				{
					std::istringstream temp(param[indx]);
					int res = 0; // C++98 leaves res untouched when >> fails
					temp >> res;
					chan->setLimit(res);
					args += " " +param[indx];
					indx++; 
				}
				else if (!adding)
					chan->setLimit(0);
				mods += mode[i];
				break ;
			case ('o') :
				if (indx < param.size())
				{
					Client *client = s.findByNick(param[indx]);
					if (client && chan->hasClient(client))
					{
						if (adding)
							chan->addOperator(client);
						else
							chan->removeOperator(client);
						args += " " +param[indx];
					}
					indx++;
					mods += mode[i];
					break ;
				}
		}
	}
	if (mods.size() > 1)
		{
			std::string msg = ":"+c->getPrefix()+" MODE "+param[0]+" "+mods+args+"\r\n";
			s.broadcastChannel(chan, msg);
		}
}