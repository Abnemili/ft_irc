#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include "Replies.hpp"

static std::vector<std::string> splitComma(const std::string &s) {
    std::vector<std::string> out;
    std::string tok;
    for (size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == ',') {
            if (!tok.empty()) { out.push_back(tok); tok.clear(); }
        } else tok += s[i];
    }
    return out;
}

void cmdPart(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (p.empty()) { srv.sendNum(c, ERR_NEEDMOREPARAMS, "PART :Not enough params"); return; }

    std::string reason = p.size() > 1 ? p[1] : c->getNick();
    std::vector<std::string> names = splitComma(p[0]);

    for (size_t i = 0; i < names.size(); ++i) {
        Channel *ch = srv.findChannel(names[i]);
        if (!ch)               { srv.sendNum(c, ERR_NOSUCHCHANNEL, names[i] + " :No such channel"); continue; }
        if (!ch->hasClient(c)) { srv.sendNum(c, ERR_NOTONCHANNEL,  names[i] + " :Not on channel");  continue; }

        std::string msg = ":" + c->getPrefix() + " PART " + names[i] + " :" + reason + "\r\n";
        srv.sendRaw(c->getFd(), msg);
        srv.broadcastChannel(ch, msg, c);
        ch->removeClient(c);
        srv.removeChannelIfEmpty(names[i]);
    }
}