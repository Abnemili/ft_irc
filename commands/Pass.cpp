#include "Commands.hpp"
#include "Replies.hpp"

void cmdPass(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (c->isRegistered())
	{
		s.sendNum(c, ERR_ALREADYREGISTRED, ":You may not reregister");
		return ;
	}
	if (param.empty())
	{
		s.sendNum(c, ERR_NEEDMOREPARAMS, "PASS :Not enough parameters!");
		return ;
	}
	if (param[0] != s.getPassword())
	{
		// Drop the connection instead of leaving it half-open forever.
		s.sendNum(c, ERR_PASSWDMISMATCH, ":Password incorrect");
		s.sendRaw(c->getFd(), "ERROR :Access denied - bad password\r\n");
		c->markClose();
		return ;
	}
	c->setAuthenticated(true);
}
