#include "Server.hpp"
#include "Client.hpp"
#include "Replies.hpp"

void cmdPass(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (c->isRegistered()) { srv.sendNum(c, ERR_ALREADYREGISTERED, ":Already registered"); return; }
    if (p.empty())          { srv.sendNum(c, ERR_NEEDMOREPARAMS, "PASS :Not enough params"); return; }
    if (p[0] != srv.getPassword()) { srv.sendNum(c, ERR_PASSWDMISMATCH, ":Password incorrect"); return; }
    c->setAuthenticated(true);
}