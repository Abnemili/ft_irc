#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include "Helpers.hpp"

void cmdPing(Server &srv, Client *c, const std::vector<std::string> &p) {
    std::string token = p.empty() ? SERVER_NAME : p[0];
    srv.sendRaw(c->getFd(), ":" SERVER_NAME " PONG " SERVER_NAME " :" + token + "\r\n");
}

void cmdQuit(Server &srv, Client *c, const std::vector<std::string> &p) {
    (void)p;
    srv.sendRaw(c->getFd(), "ERROR :Closing connection\r\n");
    srv.removeClient(c->getFd());
}

void cmdNames(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (p.empty()) return;
    Channel *ch = srv.findChannel(p[0]);
    if (ch) srv.sendNames(c, ch);
}

void cmdWho(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (p.empty()) return;
    Channel *ch = srv.findChannel(p[0]);
    if (ch) Helpers::sendWhoReply(srv, c, ch, p[0]);
}