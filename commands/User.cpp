#include "Commands.hpp"
#include "Replies.hpp"

void cmdUser(Server &s, Client *c, const std::vector<std::string> &param)
{
	if (c->isRegistered())
    {
        s.sendNum(c, ERR_ALREADYREGISTRED, ": Client Already registered!");
        return ;
    }
    if (param.size() < 4)
    {
        s.sendNum(c, ERR_NEEDMOREPARAMS, "USER: Not enough parameters!");
        return ;
    }
    c->setUser(param[0]);
    c->setRealname(param[3]);
    s.tryRegister(c);
}