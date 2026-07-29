#include "Commands.hpp"
#include "Replies.hpp"

// Both of these were declared in Commands.hpp but never defined, so HexChat's
// post-join WHO/NAMES only ever got a 421.
void cmdNames(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.empty())
	{
		s.sendNum(c, RPL_ENDOFNAMES, "* :End of /NAMES list");
		return ;
	}
	Channel *chan = s.findChannel(param[0]);
	if (!chan)
	{
		s.sendNum(c, RPL_ENDOFNAMES, param[0] + " :End of /NAMES list");
		return ;
	}
	s.sendNames(c, chan);
}

void cmdWho(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (param.empty())
	{
		s.sendNum(c, RPL_ENDOFWHO, "* :End of /WHO list");
		return ;
	}
	Channel *chan = s.findChannel(param[0]);
	if (chan)
	{
		const std::set<Client *> &members = chan->getClients();
		for (std::set<Client *>::const_iterator it = members.begin(); it != members.end(); ++it)
		{
			std::string flags = "H";
			if (chan->isOperator(*it)) flags += "@";
			s.sendNum(c, RPL_WHOREPLY, chan->getName() + " " + (*it)->getUser()
			          + " localhost " SERVER_NAME " " + (*it)->getNick()
			          + " " + flags + " :0 " + (*it)->getRealname());
		}
	}
	s.sendNum(c, RPL_ENDOFWHO, param[0] + " :End of /WHO list");
}
