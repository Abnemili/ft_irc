#include "Commands.hpp"
#include "Replies.hpp"

void cmdPass(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (c->isRegistered())
	{
		s.sendNum(c, ERR_NICKNAMEINUSE, ": Already Registered!");
		return ;
	}
	if (param.empty())
	{
		s.sendNum(c, ERR_NEEDMOREPARAMS, "PASS: Not enough parameters!");
		return ;
	}
	if (param[0] != s.getPassword())
	{
		s.sendNum(c, ERR_PASSWDMISMATCH, ": Wrong Password!");
		return ;
	}
	c->setAuthenticated(true);
}