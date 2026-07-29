#include "Commands.hpp"
#include "Replies.hpp"
#include <sstream>

// Strict positive integer, so a junk argument to +l can never leave the limit
// holding an indeterminate value.
static bool parseLimit(const std::string &arg, int &out)
{
	if (arg.empty() || arg.size() > 9)
		return (false);
	for (size_t i = 0; i < arg.size(); i++)
		if (arg[i] < '0' || arg[i] > '9')
			return (false);
	std::istringstream in(arg);
	int value = 0;
	in >> value;
	if (in.fail() || value <= 0)
		return (false);
	out = value;
	return (true);
}

void cmdMode(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.empty())
	{
		s.sendNum(c, ERR_NEEDMOREPARAMS, "MODE :Not enough parameters!");
		return ;
	}
	if (param[0].empty() || (param[0][0] != '#' && param[0][0] != '&'))
		return ;
	Channel *chan = s.findChannel(param[0]);
	if (!chan)
	{
		s.sendNum(c, ERR_NOSUCHCHANNEL, param[0] + " :No such channel!");
		return ;
	}
	std::string ch_name = chan->getName();
	if (param.size() == 1)
	{
		std::string flags = "+";
		if (chan->isInviteOnly())      flags += "i";
		if (chan->isTopicRestricted()) flags += "t";
		if (!chan->getKey().empty())   flags += "k";
		if (chan->getLimit() != 0)     flags += "l";
		s.sendNum(c, RPL_CHANNELMODEIS, ch_name + " " + flags);
		return ;
	}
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

	std::string mode   = param[1];
	size_t      indx   = 2;
	bool        adding = true;
	char        shown  = 0;      // last sign written into mods
	std::string mods;
	std::string args;

	for (size_t i = 0; i < mode.size(); i++)
	{
		char ch = mode[i];
		if (ch == '+' || ch == '-')
		{
			adding = (ch == '+');
			continue ;
		}
		bool        applied = true;
		std::string arg;

		switch (ch)
		{
			case 'i':
				chan->setInviteOnly(adding);
				break ;
			case 't':
				chan->setTopicRestricted(adding);
				break ;
			case 'k':
				if (adding)
				{
					if (indx >= param.size()) { applied = false; break; }
					arg = param[indx++];
					chan->setKey(arg);
				}
				else
					chan->setKey("");
				break ;
			case 'l':
				if (adding)
				{
					if (indx >= param.size()) { applied = false; break; }
					arg = param[indx++];
					int limit = 0;
					if (!parseLimit(arg, limit)) { applied = false; break; }
					chan->setLimit(limit);
				}
				else
					chan->setLimit(0);
				break ;
			case 'o':
			{
				if (indx >= param.size()) { applied = false; break; }
				arg = param[indx++];
				Client *target = s.findByNick(arg);
				if (!target || !chan->hasClient(target))
				{
					s.sendNum(c, ERR_USERNOTINCHANNEL, arg + " " + ch_name + " :They aren't on that channel!");
					applied = false;
					break ;
				}
				arg = target->getNick();
				if (adding) chan->addOperator(target);
				else        chan->removeOperator(target);
				break ;
			}
			default:
				applied = false;
				break ;
		}
		if (!applied)
			continue ;
		// Only announce what actually took effect, and only repeat the sign
		// when it changes.
		char sign = adding ? '+' : '-';
		if (shown != sign)
		{
			mods += sign;
			shown = sign;
		}
		mods += ch;
		if (!arg.empty())
			args += " " + arg;
	}
	if (!mods.empty())
		s.broadcastChannel(chan, ":" + c->getPrefix() + " MODE " + ch_name + " " + mods + args + "\r\n");
}
