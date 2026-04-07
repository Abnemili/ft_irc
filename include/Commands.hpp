#pragma once
#include <vector>
#include <string>

class Server;
class Client;

void cmdPass   (Server &srv, Client *c, const std::vector<std::string> &p);
void cmdNick   (Server &srv, Client *c, const std::vector<std::string> &p);
void cmdUser   (Server &srv, Client *c, const std::vector<std::string> &p);
void cmdJoin   (Server &srv, Client *c, const std::vector<std::string> &p);
void cmdPart   (Server &srv, Client *c, const std::vector<std::string> &p);
void cmdPrivmsg(Server &srv, Client *c, const std::vector<std::string> &p);
void cmdKick   (Server &srv, Client *c, const std::vector<std::string> &p);
void cmdInvite (Server &srv, Client *c, const std::vector<std::string> &p);
void cmdTopic  (Server &srv, Client *c, const std::vector<std::string> &p);
void cmdMode   (Server &srv, Client *c, const std::vector<std::string> &p);