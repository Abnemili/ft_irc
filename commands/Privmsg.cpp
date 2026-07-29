#include "Commands.hpp"
#include "Replies.hpp"

// PRIVMSG and NOTICE are the same routing logic; NOTICE must never generate a
// reply of its own, so errors are suppressed for it.
static void deliver(Server &s, Client *c, const std::vector<std::string> &param,
                    const std::string &verb, bool quiet)
{
	if (param.empty())
	{
		if (!quiet) s.sendNum(c, ERR_NEEDMOREPARAMS, verb + " :No recipient given!");
		return ;
	}
	if (param.size() < 2)
	{
		if (!quiet) s.sendNum(c, ERR_NEEDMOREPARAMS, verb + " :No text to send!");
		return ;
	}
	// Without a leading ':' the text arrives split across params; keep all of it.
	std::string text = param[1];
	for (size_t i = 2; i < param.size(); i++)
		text += " " + param[i];

	const std::string &target = param[0];
	if (target[0] == '#' || target[0] == '&')
	{
		Channel *chan = s.findChannel(target);
		if (!chan)
		{
			if (!quiet) s.sendNum(c, ERR_NOSUCHCHANNEL, target + " :No such channel!");
			return ;
		}
		if (!chan->hasClient(c))
		{
			if (!quiet) s.sendNum(c, ERR_CANNOTSENDTOCHAN, chan->getName() + " :Cannot send to channel!");
			return ;
		}
		s.broadcastChannel(chan, ":" + c->getPrefix() + " " + verb + " " + chan->getName() + " :" + text + "\r\n", c);
	}
	else
	{
		Client *dest = s.findByNick(target);
		if (!dest)
		{
			if (!quiet) s.sendNum(c, ERR_NOSUCHNICK, target + " :No such nick!");
			return ;
		}
		s.sendRaw(dest->getFd(), ":" + c->getPrefix() + " " + verb + " " + dest->getNick() + " :" + text + "\r\n");
	}
}

void cmdPrivmsg(Server &s, Client *c, const std::vector<std::string> &param)
{
	deliver(s, c, param, "PRIVMSG", false);
}

void cmdNotice(Server &s, Client *c, const std::vector<std::string> &param)
{
	deliver(s, c, param, "NOTICE", true);
}
