#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include "Replies.hpp"
#include "Commands.hpp"


void cmdInvite(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (p.size()<2) { srv.sendNum(c,ERR_NEEDMOREPARAMS,"INVITE :Not enough params"); return; }
    Channel *ch = srv.findChannel(p[1]);
    if (!ch)               { srv.sendNum(c,ERR_NOSUCHCHANNEL,p[1]+" :No such channel"); return; }
    if (!ch->hasClient(c)) { srv.sendNum(c,ERR_NOTONCHANNEL,p[1]+" :Not on channel"); return; }
    if (!ch->isOperator(c)){ srv.sendNum(c,ERR_CHANOPRIVSNEEDED,p[1]+" :Not operator"); return; }
    Client *target = srv.findByNick(p[0]);
    if (!target) { srv.sendNum(c,ERR_NOSUCHNICK,p[0]+" :No such nick"); return; }
    if (ch->hasClient(target)) { srv.sendNum(c,ERR_USERONCHANNEL,p[0]+" "+p[1]+" :already on channel"); return; }
    ch->addInvite(target);
    srv.sendNum(c, RPL_INVITING, p[0]+" "+p[1]);
    srv.sendRaw(target->getFd(), ":"+c->getPrefix()+" INVITE "+p[0]+" :"+p[1]+"\r\n");
}