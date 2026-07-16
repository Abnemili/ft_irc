#include "Commands.hpp"
#include "Replies.hpp"

void cmdInvite(Server &s, Client *c, const std::vector<std::string> &param)
{
    if (param.size() < 2)
    {
        s.sendNum(c, ERR_NEEDMOREPARAMS, "not enough parameters!");
        return ;
    }
    std::string nickname = param[0];
    Client *target = s.findByNick(nickname);
    if (!target)
    {
        s.sendNum(c, ERR_NOSUCHNICK, "client not found!");
        return ;
    }
    std::string ch_name = param[1];
    Channel *chan = s.findChannel(ch_name);
    if (!chan)
    {
        s.sendNum(c, ERR_NOSUCHCHANNEL, "channel not found!");
        return ;
    }
    if (!chan->hasClient(c))
    {
        s.sendNum(c, ERR_NOTONCHANNEL, "you're not in channel!");
        return ;
    }
    if (!chan->isOperator(c))
    {
        s.sendNum(c, ERR_CHANOPRIVSNEEDED, "you need to be an operator!");
        return ;
    }
    if (chan->hasClient(target))
    {
        s.sendNum(c, ERR_USERONCHANNEL, "user already in channel!");
        return ;
    }
    chan->addInvite(target);
    s.sendNum(c, RPL_INVITING, "you invited " + nickname + "in" + ch_name);
    std::string msg = ":" + c->getPrefix() + " INVITE " + nickname + " :" + ch_name + "\r\n";
    s.sendRaw(target->getFd(), msg);
}