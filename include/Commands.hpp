#ifndef COMMANDS_HPP
#define COMMANDS_HPP

#include "Client.hpp"
#include "Server.hpp"
#include <string>
#include <vector>

void cmdPass(Server &s, Client *c, const std::vector<std::string> &param);
void cmdNick(Server &s, Client *c, const std::vector<std::string> &param);
void cmdUser(Server &s, Client *c, const std::vector<std::string> &param);
void cmdJoin(Server &s, Client *c, const std::vector<std::string> &param);
void cmdPrivmsg(Server &s, Client *c, const std::vector<std::string> &param);
void cmdNotice(Server &s, Client *c, const std::vector<std::string> &param);
void cmdPart(Server &s, Client *c, const std::vector<std::string> &param);
void cmdKick(Server &s, Client *c, const std::vector<std::string> &param);
void cmdInvite(Server &s, Client *c, const std::vector<std::string> &param);
void cmdTopic(Server &s, Client *c, const std::vector<std::string> &param);
void cmdMode(Server &s, Client *c, const std::vector<std::string> &param);
void cmdNames(Server &s, Client *c, const std::vector<std::string> &param);
void cmdWho(Server &s, Client *c, const std::vector<std::string> &param);

#endif