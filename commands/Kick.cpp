// #include "Server.hpp"
// #include "Client.hpp"
// #include "Channel.hpp"
// #include "Commands.hpp"
// #include "Replies.hpp"

// void cmdKick(Server &srv, Client *c, const std::vector<std::string> &p) {
//     if (p.size()<2) { srv.sendNum(c,ERR_NEEDMOREPARAMS,"KICK :Not enough params"); return; }
//     Channel *ch = srv.findChannel(p[0]);
//     if (!ch)                { srv.sendNum(c,ERR_NOSUCHCHANNEL,p[0]+" :No such channel"); return; }
//     if (!ch->isOperator(c)) { srv.sendNum(c,ERR_CHANOPRIVSNEEDED,p[0]+" :Not a channel operator"); return; }
//     Client *target = srv.findByNick(p[1]);
//     if (!target||!ch->hasClient(target)) { srv.sendNum(c,ERR_NOTONCHANNEL,p[0]+" :User not on channel"); return; }
//     std::string reason = p.size()>2 ? p[2] : c->getNick();
//     std::string msg = ":"+c->getPrefix()+" KICK "+p[0]+" "+p[1]+" :"+reason+"\r\n";
//     srv.broadcastChannel(ch, msg);
//     srv.sendRaw(target->getFd(), msg);
//     ch->removeClient(target);
// }

#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include "Commands.hpp"
#include "Replies.hpp"

/**
 * KICK Command - Refactored to fix double-messaging
 */
void cmdKick(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (p.size() < 2) { 
        srv.sendNum(c, ERR_NEEDMOREPARAMS, "KICK :Not enough parameters"); 
        return; 
    }

    const std::string &channelName = p[0];
    const std::string &nickname = p[1];

    Channel *ch = srv.findChannel(channelName);
    if (!ch) { 
        srv.sendNum(c, ERR_NOSUCHCHANNEL, channelName + " :No such channel"); 
        return; 
    }

    if (!ch->isOperator(c)) { 
        srv.sendNum(c, ERR_CHANOPRIVSNEEDED, channelName + " :You're not channel operator"); 
        return; 
    }

    Client *target = srv.findByNick(nickname);
    // Use ERR_NOTONCHANNEL (442) as defined in your project
    if (!target || !ch->hasClient(target)) { 
        srv.sendNum(c, ERR_NOTONCHANNEL, nickname + " " + channelName + " :They aren't on that channel"); 
        return; 
    }

    std::string reason = (p.size() > 2) ? p[2] : c->getNick();
    std::string msg = ":" + c->getPrefix() + " KICK " + channelName + " " + nickname + " :" + reason + "\r\n";

    // Broadcast sends to everyone currently in the channel, including the target
    srv.broadcastChannel(ch, msg);

    // Now remove the client from the channel state
    ch->removeClient(target);
}