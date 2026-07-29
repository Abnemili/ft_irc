#include "Commands.hpp"
#include "Replies.hpp"

void cmdUser(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (c->isRegistered())
	{
		s.sendNum(c, ERR_ALREADYREGISTRED, ":You may not reregister");
		return ;
	}
	if (param.size() < 4)
	{
		s.sendNum(c, ERR_NEEDMOREPARAMS, "USER :Not enough parameters!");
		return ;
	}
	std::string realname = param[3];
	for (size_t i = 4; i < param.size(); i++)
		realname += " " + param[i];

	c->setUser(param[0]);
	c->setRealname(realname);
	s.tryRegister(c);
}
