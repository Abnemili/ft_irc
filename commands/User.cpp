#include "Server.hpp"
#include "Client.hpp"
#include "Commands.hpp"
#include "Replies.hpp"

void cmdUser(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (c->isRegistered()) { srv.sendNum(c, ERR_ALREADYREGISTERED, ":Already registered"); return; }
    if (p.size() < 4)      { srv.sendNum(c, ERR_NEEDMOREPARAMS, "USER :Not enough params"); return; }
    c->setUser(p[0]);
    c->setRealname(p[3]);
    srv.tryRegister(c);
}