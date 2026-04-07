#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include "Replies.hpp"
#include "Commands.hpp"

void cmdTopic(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (p.empty()) { srv.sendNum(c,ERR_NEEDMOREPARAMS,"TOPIC :Not enough params"); return; }
    Channel *ch = srv.findChannel(p[0]);
    if (!ch)               { srv.sendNum(c,ERR_NOSUCHCHANNEL,p[0]+" :No such channel"); return; }
    if (!ch->hasClient(c)) { srv.sendNum(c,ERR_NOTONCHANNEL,p[0]+" :Not on channel"); return; }
    if (p.size()==1) {
        if (ch->getTopic().empty()) srv.sendNum(c,RPL_NOTOPIC,p[0]+" :No topic is set");
        else                        srv.sendNum(c,RPL_TOPIC,p[0]+" :"+ch->getTopic());
        return;
    }
    if (ch->isTopicRestricted()&&!ch->isOperator(c)){
        srv.sendNum(c,ERR_CHANOPRIVSNEEDED,p[0]+" :Not a channel operator"); return;
    }
    ch->setTopic(p[1]);
    std::string msg = ":"+c->getPrefix()+" TOPIC "+p[0]+" :"+p[1]+"\r\n";
    srv.broadcastChannel(ch, msg);
    srv.sendRaw(c->getFd(), msg);
}   