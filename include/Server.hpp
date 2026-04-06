#pragma once
#include <vector>
#include <map>
#include <string>
#include <poll.h>
#include "Client.hpp"
#include "Channel.hpp"

#define MAX_CLIENTS 100
#define SERVER_NAME "ircserv"

class Server {
public:
    Server(int port, const std::string &password);
    ~Server();

    void run();

private:
    int                         _port;
    int                         _serverFd;
    std::string                 _password;
    std::vector<pollfd>         _pollfds;
    std::map<int, Client*>      _clients;       // fd -> Client
    std::map<std::string, Channel*> _channels;  // name -> Channel

    void    _acceptClient();
    void    _handleClient(int fd);
    void    _removeClient(int fd);
    void    _processMessage(Client *client, const std::string &line);

    // Command handlers
    void    _cmdPass(Client *c, const std::vector<std::string> &params);
    void    _cmdNick(Client *c, const std::vector<std::string> &params);
    void    _cmdUser(Client *c, const std::vector<std::string> &params);
    void    _cmdJoin(Client *c, const std::vector<std::string> &params);
    void    _cmdPart(Client *c, const std::vector<std::string> &params);
    void    _cmdPrivmsg(Client *c, const std::vector<std::string> &params);
    void    _cmdKick(Client *c, const std::vector<std::string> &params);
    void    _cmdInvite(Client *c, const std::vector<std::string> &params);
    void    _cmdTopic(Client *c, const std::vector<std::string> &params);
    void    _cmdMode(Client *c, const std::vector<std::string> &params);
    void    _cmdQuit(Client *c, const std::vector<std::string> &params);
    void    _cmdPing(Client *c, const std::vector<std::string> &params);

    Channel *_getOrCreateChannel(const std::string &name);
    void     _sendToClient(int fd, const std::string &msg);
    void     _broadcastChannel(Channel *ch, const std::string &msg, Client *exclude = NULL);
    void     _tryRegister(Client *c);
};