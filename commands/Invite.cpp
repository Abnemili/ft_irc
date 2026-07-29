#include "Commands.hpp"
#include "Replies.hpp"

void cmdInvite(Server &s, Client *c, const std::vector<std::string> &param)
{
    if (param.size() < 2)
    {
        s.sendNum(c, ERR_NEEDMOREPARAMS, "INVITE :Not enough parameters!");
        return ;
    }
    std::string nickname = param[0];
    Client *target = s.findByNick(nickname);
    if (!target)
    {
        s.sendNum(c, ERR_NOSUCHNICK, nickname + " :No such nick!");
        return ;
    }
    Channel *chan = s.findChannel(param[1]);
    if (!chan)
    {
        s.sendNum(c, ERR_NOSUCHCHANNEL, param[1] + " :No such channel!");
        return ;
    }
    std::string ch_name = chan->getName();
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
    if (chan->hasClient(target))
    {
        s.sendNum(c, ERR_USERONCHANNEL, target->getNick() + " " + ch_name + " :is already on channel!");
        return ;
    }
    chan->addInvite(target);
    s.sendNum(c, RPL_INVITING, target->getNick() + " " + ch_name);
    s.sendRaw(target->getFd(), ":" + c->getPrefix() + " INVITE " + target->getNick() + " :" + ch_name + "\r\n");
}