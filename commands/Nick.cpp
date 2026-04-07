#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include "Replies.hpp"
#include "Commands.hpp"
#include <set>

void cmdNick(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (p.empty()) { srv.sendNum(c, ERR_NONICKNAMEGIVEN, ":No nickname given"); return; }
    const std::string &newNick = p[0];
    if (newNick.empty() || newNick.size() > 9) {
        srv.sendNum(c, ERR_ERRONEUSNICKNAME, newNick + " :Erroneous nickname"); return;
    }
    Client *existing = srv.findByNick(newNick);
    if (existing && existing != c) {
        srv.sendNum(c, ERR_NICKNAMEINUSE, "* " + newNick + " :Nickname in use"); return;
    }
    std::string oldPrefix = c->getPrefix();
    c->setNick(newNick);
    if (c->isRegistered()) {
        std::string msg = ":" + oldPrefix + " NICK :" + newNick + "\r\n";
        std::set<int> notified;
        std::vector<Channel*> chans = srv.clientChannels(c);
        for (size_t i = 0; i < chans.size(); ++i) {
            const std::set<Client*> &members = chans[i]->getClients();
            for (std::set<Client*>::const_iterator it = members.begin(); it != members.end(); ++it)
                if (notified.insert((*it)->getFd()).second)
                    srv.sendRaw((*it)->getFd(), msg);
        }
        if (notified.find(c->getFd()) == notified.end())
            srv.sendRaw(c->getFd(), msg);
    }
    srv.tryRegister(c);
}