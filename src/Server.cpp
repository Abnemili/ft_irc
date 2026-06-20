#include "Server.hpp"
#include "Parser.hpp"
#include "Replies.hpp"
#include "Commands.hpp"
#include "Helpers.hpp"
#include <iostream>
#include <cstring>
#include <cerrno>
#include <unistd.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <csignal>

static bool s_running = true;
static void sigHandler(int) { s_running = false; }

// ─── Lifecycle ───────────────────────────────────────────────────────────────

Server::Server(int port, const std::string &password)
    : _port(port), _serverFd(-1), _password(password)
{
    signal(SIGINT,  sigHandler);  // Ctrl+C shuts down cleanly
    signal(SIGTERM, sigHandler);  // OS termination shuts down cleanly
    signal(SIGPIPE, SIG_IGN);     // never crash on a dead client socket

    _serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (_serverFd < 0)
        throw std::runtime_error("socket() failed");

    int opt = 1;
    setsockopt(_serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    fcntl(_serverFd, F_SETFL, O_NONBLOCK);

    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(_port);

    if (bind(_serverFd, (sockaddr *)&addr, sizeof(addr)) < 0)
        throw std::runtime_error("bind() failed");
    if (listen(_serverFd, SOMAXCONN) < 0)
        throw std::runtime_error("listen() failed");

    pollfd pfd = { _serverFd, POLLIN, 0 };
    _pollfds.push_back(pfd);
}

Server::~Server() {
    for (std::map<int, Client *>::iterator it = _clients.begin(); it != _clients.end(); ++it)
        delete it->second;
    for (std::map<std::string, Channel *>::iterator it = _channels.begin(); it != _channels.end(); ++it)
        delete it->second;
    close(_serverFd);
}

// ─── Main loop ───────────────────────────────────────────────────────────────

void Server::run() {
    while (s_running) {
        int ret = poll(&_pollfds[0], _pollfds.size(), 100);
        if (ret < 0) {
            if (errno == EINTR) continue;
            break;
        }
        for (size_t i = 0; i < _pollfds.size(); ++i) {
            if (!(_pollfds[i].revents & POLLIN)) continue;
            if (_pollfds[i].fd == _serverFd)
                _acceptClient();
            else
                _handleClient(_pollfds[i].fd);
        }
    }
    std::cout << "\n[server] shutdown\n";
}

// ─── Connection handling ─────────────────────────────────────────────────────

void Server::_acceptClient() {
    sockaddr_in addr;
    socklen_t   len = sizeof(addr);
    int fd = accept(_serverFd, (sockaddr *)&addr, &len);
    if (fd < 0) return;

    fcntl(fd, F_SETFL, O_NONBLOCK);
    _clients[fd] = new Client(fd);

    pollfd pfd = { fd, POLLIN, 0 };
    _pollfds.push_back(pfd);

    std::cout << "[+] fd=" << fd << "\n";
}

void Server::_removeClient(int fd) {
    std::map<int, Client *>::iterator ci = _clients.find(fd);
    if (ci == _clients.end()) return;
    Client *c = ci->second;

    for (std::map<std::string, Channel *>::iterator it = _channels.begin(); it != _channels.end(); ) {
        Channel *ch = it->second;
        if (ch->hasClient(c)) {
            broadcastChannel(ch, ":" + c->getPrefix() + " QUIT :disconnected\r\n", c);
            ch->removeClient(c);
        }
        if (ch->isEmpty()) { delete ch; _channels.erase(it++); }
        else ++it;
    }

    for (size_t i = 0; i < _pollfds.size(); ++i) {
        if (_pollfds[i].fd == fd) { _pollfds.erase(_pollfds.begin() + i); break; }
    }
    close(fd);
    delete c;
    _clients.erase(ci);
    std::cout << "[-] fd=" << fd << "\n";
}

void Server::_handleClient(int fd) {
    char buf[512];
    int n = recv(fd, buf, sizeof(buf) - 1, 0);
    if (n <= 0) { _removeClient(fd); return; }

    Client *c = _clients[fd];
    c->appendBuffer(std::string(buf, n));

    std::string &rbuf = c->getBufferRef();
    size_t pos;
    while ((pos = rbuf.find('\n')) != std::string::npos) {
        std::string line = rbuf.substr(0, pos);
        rbuf.erase(0, pos + 1);
        if (!line.empty())
            _dispatch(c, Parser::parse(line));
    }
}

// ─── Dispatch ────────────────────────────────────────────────────────────────

void Server::_dispatch(Client *c, const Message &msg) {
    if (msg.command.empty()) return;

    const std::string &cmd = msg.command;
    const std::vector<std::string> &p = msg.params;

    // commands allowed before registration
    if (cmd == "PASS") { cmdPass(*this, c, p); return; }
    if (cmd == "NICK") { cmdNick(*this, c, p); return; }
    if (cmd == "USER") { cmdUser(*this, c, p); return; }
    if (cmd == "PING") { cmdPing(*this, c, p); return; }
    if (cmd == "QUIT") { cmdQuit(*this, c, p); return; }
    if (cmd == "PONG") return;

    if (!c->isRegistered()) {
        sendNum(c, ERR_NOTREGISTERED, "* :You have not registered");
        return;
    }

    if      (cmd == "JOIN")    cmdJoin(*this, c, p);
    else if (cmd == "PART")    cmdPart(*this, c, p);
    else if (cmd == "PRIVMSG") cmdPrivmsg(*this, c, p);
    else if (cmd == "NOTICE")  cmdPrivmsg(*this, c, p);
    else if (cmd == "KICK")    cmdKick(*this, c, p);
    else if (cmd == "INVITE")  cmdInvite(*this, c, p);
    else if (cmd == "TOPIC")   cmdTopic(*this, c, p);
    else if (cmd == "MODE")    cmdMode(*this, c, p);
    else if (cmd == "NAMES")   cmdNames(*this, c, p);
    else if (cmd == "WHO")     cmdWho(*this, c, p);
    else
        sendNum(c, ERR_UNKNOWNCOMMAND, c->getNick() + " " + cmd + " :Unknown command");
}

// ─── Shared helpers used across command files ───────────────────────────────

void Server::sendNum(Client *c, const std::string &num, const std::string &rest) {
    std::string msg = ":" SERVER_NAME " " + num + " " + c->getNick() + " " + rest + "\r\n";
    ::send(c->getFd(), msg.c_str(), msg.size(), 0);
}

void Server::sendRaw(int fd, const std::string &msg) {
    ::send(fd, msg.c_str(), msg.size(), 0);
}

void Server::broadcastChannel(Channel *ch, const std::string &msg, Client *exclude) {
    const std::set<Client *> &members = ch->getClients();
    for (std::set<Client *>::const_iterator it = members.begin(); it != members.end(); ++it)
        if (*it != exclude) sendRaw((*it)->getFd(), msg);
}

void Server::sendNames(Client *c, Channel *ch) {
    std::string list;
    const std::set<Client *> &members = ch->getClients();
    for (std::set<Client *>::const_iterator it = members.begin(); it != members.end(); ++it) {
        if (!list.empty()) list += " ";
        if (ch->isOperator(*it)) list += "@";
        list += (*it)->getNick();
    }
    sendNum(c, RPL_NAMREPLY,   "= " + ch->getName() + " :" + list);
    sendNum(c, RPL_ENDOFNAMES, ch->getName() + " :End of /NAMES list");
}

void Server::tryRegister(Client *c) {
    if (c->isRegistered() || !c->isAuthenticated()) return;
    if (c->getNick() == "*" || c->getUser().empty()) return;

    c->setState(REGISTERED);
    sendNum(c, RPL_WELCOME,  ":Welcome to the IRC Network " + c->getPrefix());
    sendNum(c, RPL_YOURHOST, ":Your host is " SERVER_NAME);
}

void Server::removeClient(int fd) { _removeClient(fd); }

Channel *Server::getOrCreateChannel(const std::string &name) {
    if (_channels.find(name) == _channels.end())
        _channels[name] = new Channel(name);
    return _channels[name];
}

Channel *Server::findChannel(const std::string &name) {
    std::map<std::string, Channel *>::iterator it = _channels.find(name);
    return it == _channels.end() ? NULL : it->second;
}

void Server::removeChannelIfEmpty(const std::string &name) {
    std::map<std::string, Channel *>::iterator it = _channels.find(name);
    if (it != _channels.end() && it->second->isEmpty()) {
        delete it->second;
        _channels.erase(it);
    }
}

Client *Server::findByNick(const std::string &nick) {
    for (std::map<int, Client *>::iterator it = _clients.begin(); it != _clients.end(); ++it)
        if (it->second->getNick() == nick) return it->second;
    return NULL;
}

std::vector<Channel *> Server::clientChannels(Client *c) {
    std::vector<Channel *> out;
    for (std::map<std::string, Channel *>::iterator it = _channels.begin(); it != _channels.end(); ++it)
        if (it->second->hasClient(c)) out.push_back(it->second);
    return out;
}