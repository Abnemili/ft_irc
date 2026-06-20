#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include "Replies.hpp"

void cmdKick(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (p.size() < 2) { srv.sendNum(c, ERR_NEEDMOREPARAMS, "KICK :Not enough params"); return; }

    Channel *ch = srv.findChannel(p[0]);
    if (!ch)                { srv.sendNum(c, ERR_NOSUCHCHANNEL,    p[0] + " :No such channel"); return; }
    if (!ch->isOperator(c)) { srv.sendNum(c, ERR_CHANOPRIVSNEEDED, p[0] + " :Not a channel operator"); return; }

    Client *target = srv.findByNick(p[1]);
    if (!target || !ch->hasClient(target)) {
        srv.sendNum(c, ERR_NOTONCHANNEL, p[0] + " :User not on channel"); return;
    }

    std::string reason = p.size() > 2 ? p[2] : c->getNick();
    std::string msg = ":" + c->getPrefix() + " KICK " + p[0] + " " + p[1] + " :" + reason + "\r\n";
    srv.broadcastChannel(ch, msg);
    srv.sendRaw(target->getFd(), msg);
    ch->removeClient(target);
    srv.removeChannelIfEmpty(p[0]);
}