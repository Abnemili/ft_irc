#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include "Replies.hpp"
#include "Commands.hpp"

void cmdPrivmsg(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (p.size()<2) { srv.sendNum(c,ERR_NEEDMOREPARAMS,"PRIVMSG :Not enough params"); return; }
    const std::string &target = p[0];
    std::string msg = ":"+c->getPrefix()+" PRIVMSG "+target+" :"+p[1]+"\r\n";
    if (target[0]=='#'||target[0]=='&') {
        Channel *ch = srv.findChannel(target);
        if (!ch)               { srv.sendNum(c,ERR_NOSUCHCHANNEL,target+" :No such channel"); return; }
        if (!ch->hasClient(c)) { srv.sendNum(c,ERR_CANNOTSENDTOCHAN,target+" :Cannot send"); return; }
        srv.broadcastChannel(ch, msg, c);
    } else {
        Client *dest = srv.findByNick(target);
        if (!dest) { srv.sendNum(c,ERR_NOSUCHNICK,target+" :No such nick"); return; }
        srv.sendRaw(dest->getFd(), msg);
    }
}