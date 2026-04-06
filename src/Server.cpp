#include "Server.hpp"
#include "Replies.hpp"
#include <iostream>
#include <sstream>
#include <cstring>
#include <cerrno>
#include <unistd.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <csignal>

static bool g_running = true;
static void sigHandler(int) { g_running = false; }

// ─── Helpers ────────────────────────────────────────────────────────────────

static std::vector<std::string> split(const std::string &s, char delim) {
    std::vector<std::string> out;
    std::istringstream ss(s);
    std::string tok;
    while (std::getline(ss, tok, delim))
        if (!tok.empty()) out.push_back(tok);
    return out;
}

// Parse "CMD p1 p2 :trailing" -> { "CMD", "p1", "p2", "trailing" }
static std::vector<std::string> parseParams(const std::string &line) {
    std::vector<std::string> out;
    std::string l = line;
    // strip \r
    if (!l.empty() && l[l.size()-1] == '\r') l.erase(l.size()-1);

    // handle prefix
    if (!l.empty() && l[0] == ':') {
        size_t sp = l.find(' ');
        if (sp == std::string::npos) return out;
        l = l.substr(sp + 1);
    }

    size_t trail = l.find(" :");
    std::string trailing;
    if (trail != std::string::npos) {
        trailing = l.substr(trail + 2);
        l = l.substr(0, trail);
    }

    std::istringstream ss(l);
    std::string tok;
    while (ss >> tok) out.push_back(tok);
    if (!trailing.empty()) out.push_back(trailing);
    return out;
}

// ─── Constructor / Destructor ────────────────────────────────────────────────

Server::Server(int port, const std::string &password)
    : _port(port), _serverFd(-1), _password(password)
{
    signal(SIGINT, sigHandler);
    signal(SIGTERM, sigHandler);

    _serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (_serverFd < 0) throw std::runtime_error("socket() failed");

    int opt = 1;
    setsockopt(_serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    fcntl(_serverFd, F_SETFL, O_NONBLOCK);

    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(_port);

    if (bind(_serverFd, (sockaddr*)&addr, sizeof(addr)) < 0)
        throw std::runtime_error("bind() failed");
    if (listen(_serverFd, SOMAXCONN) < 0)
        throw std::runtime_error("listen() failed");

    pollfd pfd = { _serverFd, POLLIN, 0 };
    _pollfds.push_back(pfd);

    std::cout << "[server] listening on port " << _port << "\n";
}

Server::~Server() {
    for (std::map<int,Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it)
        delete it->second;
    for (std::map<std::string,Channel*>::iterator it = _channels.begin(); it != _channels.end(); ++it)
        delete it->second;
    close(_serverFd);
}

// ─── Main loop ───────────────────────────────────────────────────────────────

void Server::run() {
    while (g_running) {
        int ret = poll(&_pollfds[0], _pollfds.size(), 100);
        if (ret < 0) { if (errno == EINTR) continue; break; }

        for (size_t i = 0; i < _pollfds.size(); ++i) {
            if (!(_pollfds[i].revents & POLLIN)) continue;
            if (_pollfds[i].fd == _serverFd)
                _acceptClient();
            else
                _handleClient(_pollfds[i].fd);
        }
    }
    std::cout << "\n[server] shutting down\n";
}

// ─── Accept ──────────────────────────────────────────────────────────────────

void Server::_acceptClient() {
    sockaddr_in addr;
    socklen_t len = sizeof(addr);
    int fd = accept(_serverFd, (sockaddr*)&addr, &len);
    if (fd < 0) return;

    fcntl(fd, F_SETFL, O_NONBLOCK);
    _clients[fd] = new Client(fd);

    pollfd pfd = { fd, POLLIN, 0 };
    _pollfds.push_back(pfd);

    std::cout << "[server] client connected fd=" << fd << "\n";
}

// ─── Read & dispatch ─────────────────────────────────────────────────────────

void Server::_handleClient(int fd) {
    char buf[512];
    int n = recv(fd, buf, sizeof(buf), 0);
    if (n <= 0) { _removeClient(fd); return; }

    Client *c = _clients[fd];
    c->appendBuffer(std::string(buf, n));

    // process complete lines
    std::string &rbuf = const_cast<std::string&>(c->getBuffer());
    size_t pos;
    while ((pos = rbuf.find('\n')) != std::string::npos) {
        std::string line = rbuf.substr(0, pos);
        rbuf.erase(0, pos + 1);
        if (!line.empty())
            _processMessage(c, line);
    }
}

void Server::_removeClient(int fd) {
    Client *c = _clients[fd];
    if (!c) return;

    // remove from all channels
    for (std::map<std::string,Channel*>::iterator it = _channels.begin(); it != _channels.end(); ++it) {
        Channel *ch = it->second;
        if (ch->hasClient(c)) {
            std::string msg = ":" + c->getPrefix() + " QUIT :disconnected\r\n";
            _broadcastChannel(ch, msg, c);
            ch->removeClient(c);
        }
    }

    for (size_t i = 0; i < _pollfds.size(); ++i) {
        if (_pollfds[i].fd == fd) { _pollfds.erase(_pollfds.begin() + i); break; }
    }
    close(fd);
    delete c;
    _clients.erase(fd);
    std::cout << "[server] client disconnected fd=" << fd << "\n";
}

// ─── Message dispatch ────────────────────────────────────────────────────────

void Server::_processMessage(Client *c, const std::string &line) {
    std::vector<std::string> params = parseParams(line);
    if (params.empty()) return;

    std::string cmd = params[0];
    // uppercase
    for (size_t i = 0; i < cmd.size(); ++i)
        cmd[i] = toupper(cmd[i]);
    params.erase(params.begin());

    std::cout << "[fd=" << c->getFd() << "] " << cmd;
    for (size_t i = 0; i < params.size(); ++i) std::cout << " " << params[i];
    std::cout << "\n";

    if (cmd == "PASS")    _cmdPass(c, params);
    else if (cmd == "NICK")    _cmdNick(c, params);
    else if (cmd == "USER")    _cmdUser(c, params);
    else if (cmd == "PING")    _cmdPing(c, params);
    else if (cmd == "QUIT")    _cmdQuit(c, params);
    else if (!c->isRegistered()) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NOTREGISTERED " * :You have not registered\r\n");
    }
    else if (cmd == "JOIN")    _cmdJoin(c, params);
    else if (cmd == "PART")    _cmdPart(c, params);
    else if (cmd == "PRIVMSG") _cmdPrivmsg(c, params);
    else if (cmd == "KICK")    _cmdKick(c, params);
    else if (cmd == "INVITE")  _cmdInvite(c, params);
    else if (cmd == "TOPIC")   _cmdTopic(c, params);
    else if (cmd == "MODE")    _cmdMode(c, params);
    else
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_UNKNOWNCOMMAND " " + c->getNick() + " " + cmd + " :Unknown command\r\n");
}

// ─── Helpers ─────────────────────────────────────────────────────────────────

void Server::_sendToClient(int fd, const std::string &msg) {
    send(fd, msg.c_str(), msg.size(), 0);
}

void Server::_broadcastChannel(Channel *ch, const std::string &msg, Client *exclude) {
    const std::set<Client*> &members = ch->getClients();
    for (std::set<Client*>::const_iterator it = members.begin(); it != members.end(); ++it)
        if (*it != exclude)
            _sendToClient((*it)->getFd(), msg);
}

Channel *Server::_getOrCreateChannel(const std::string &name) {
    if (_channels.find(name) == _channels.end())
        _channels[name] = new Channel(name);
    return _channels[name];
}

// ─── Commands ────────────────────────────────────────────────────────────────

void Server::_cmdPass(Client *c, const std::vector<std::string> &params) {
    if (c->isRegistered()) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_ALREADYREGISTERED " :Already registered\r\n"); return;
    }
    if (params.empty()) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NEEDMOREPARAMS " PASS :Not enough params\r\n"); return;
    }
    if (params[0] != _password) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_PASSWDMISMATCH " :Password incorrect\r\n"); return;
    }
    c->setAuthenticated(true);
}

void Server::_cmdNick(Client *c, const std::vector<std::string> &params) {
    if (params.empty()) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NONICKNAMEGIVEN " :No nickname given\r\n"); return;
    }
    const std::string &nick = params[0];
    // check for duplicates
    for (std::map<int,Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it) {
        if (it->second != c && it->second->getNick() == nick) {
            _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NICKNAMEINUSE " * " + nick + " :Nickname in use\r\n"); return;
        }
    }
    std::string old = c->getPrefix();
    c->setNick(nick);
    if (c->isRegistered())
        _broadcastChannel(NULL, ":" + old + " NICK :" + nick + "\r\n"); // simplified; real impl broadcasts to shared channels
    _tryRegister(c);
}

void Server::_cmdUser(Client *c, const std::vector<std::string> &params) {
    if (c->isRegistered()) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_ALREADYREGISTERED " :Already registered\r\n"); return;
    }
    if (params.size() < 4) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NEEDMOREPARAMS " USER :Not enough params\r\n"); return;
    }
    c->setUser(params[0]);
    _tryRegister(c);
}

void Server::_tryRegister(Client *c) {
    if (c->isRegistered() || !c->isAuthenticated()) return;
    if (c->getNick() == "*" || c->getUser().empty()) return;
    c->setState(REGISTERED);
    _sendToClient(c->getFd(),
        ":" SERVER_NAME " " RPL_WELCOME " " + c->getNick() + " :Welcome to the IRC server " + c->getPrefix() + "\r\n");
}

void Server::_cmdPing(Client *c, const std::vector<std::string> &params) {
    std::string token = params.empty() ? SERVER_NAME : params[0];
    _sendToClient(c->getFd(), ":" SERVER_NAME " PONG " SERVER_NAME " :" + token + "\r\n");
}

void Server::_cmdQuit(Client *c, const std::vector<std::string> &params) {
    std::string reason = params.empty() ? "Client quit" : params[0];
    _sendToClient(c->getFd(), "ERROR :Closing connection (" + reason + ")\r\n");
    _removeClient(c->getFd());
}

void Server::_cmdJoin(Client *c, const std::vector<std::string> &params) {
    if (params.empty()) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NEEDMOREPARAMS " JOIN :Not enough params\r\n"); return;
    }
    std::vector<std::string> names = split(params[0], ',');
    std::vector<std::string> keys  = params.size() > 1 ? split(params[1], ',') : std::vector<std::string>();

    for (size_t i = 0; i < names.size(); ++i) {
        std::string &name = names[i];
        std::string key   = i < keys.size() ? keys[i] : "";
        Channel *ch = _getOrCreateChannel(name);

        if (ch->isInviteOnly() && !ch->isInvited(c)) {
            _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_INVITEONLYCHAN " " + c->getNick() + " " + name + " :Invite only\r\n"); continue;
        }
        if (!ch->getKey().empty() && ch->getKey() != key) {
            _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_BADCHANNELKEY " " + c->getNick() + " " + name + " :Bad key\r\n"); continue;
        }
        if (ch->getLimit() > 0 && ch->clientCount() >= ch->getLimit()) {
            _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_CHANNELISFULL " " + c->getNick() + " " + name + " :Channel full\r\n"); continue;
        }
        if (ch->hasClient(c)) continue;

        ch->addClient(c);
        if (ch->clientCount() == 1) ch->addOperator(c); // first joiner = op

        std::string joinMsg = ":" + c->getPrefix() + " JOIN :" + name + "\r\n";
        _broadcastChannel(ch, joinMsg);
        _sendToClient(c->getFd(), joinMsg);

        // send topic
        if (!ch->getTopic().empty())
            _sendToClient(c->getFd(), ":" SERVER_NAME " " RPL_TOPIC " " + c->getNick() + " " + name + " :" + ch->getTopic() + "\r\n");

        // send NAMES
        std::string nameList;
        const std::set<Client*> &members = ch->getClients();
        for (std::set<Client*>::const_iterator it = members.begin(); it != members.end(); ++it) {
            if (!nameList.empty()) nameList += " ";
            if (ch->isOperator(*it)) nameList += "@";
            nameList += (*it)->getNick();
        }
        _sendToClient(c->getFd(), ":" SERVER_NAME " " RPL_NAMREPLY " " + c->getNick() + " = " + name + " :" + nameList + "\r\n");
        _sendToClient(c->getFd(), ":" SERVER_NAME " " RPL_ENDOFNAMES " " + c->getNick() + " " + name + " :End of NAMES\r\n");
    }
}

void Server::_cmdPart(Client *c, const std::vector<std::string> &params) {
    if (params.empty()) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NEEDMOREPARAMS " PART :Not enough params\r\n"); return;
    }
    std::string reason = params.size() > 1 ? params[1] : c->getNick();
    std::vector<std::string> names = split(params[0], ',');
    for (size_t i = 0; i < names.size(); ++i) {
        std::map<std::string,Channel*>::iterator it = _channels.find(names[i]);
        if (it == _channels.end()) {
            _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NOSUCHCHANNEL " " + c->getNick() + " " + names[i] + " :No such channel\r\n"); continue;
        }
        Channel *ch = it->second;
        if (!ch->hasClient(c)) {
            _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NOTONCHANNEL " " + c->getNick() + " " + names[i] + " :Not on channel\r\n"); continue;
        }
        std::string msg = ":" + c->getPrefix() + " PART " + names[i] + " :" + reason + "\r\n";
        _sendToClient(c->getFd(), msg);
        _broadcastChannel(ch, msg, c);
        ch->removeClient(c);
        if (ch->isEmpty()) { delete ch; _channels.erase(it); }
    }
}

void Server::_cmdPrivmsg(Client *c, const std::vector<std::string> &params) {
    if (params.size() < 2) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NEEDMOREPARAMS " PRIVMSG :Not enough params\r\n"); return;
    }
    const std::string &target = params[0];
    const std::string &text   = params[1];
    std::string msg = ":" + c->getPrefix() + " PRIVMSG " + target + " :" + text + "\r\n";

    if (target[0] == '#' || target[0] == '&') {
        std::map<std::string,Channel*>::iterator it = _channels.find(target);
        if (it == _channels.end()) {
            _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NOSUCHCHANNEL " " + c->getNick() + " " + target + " :No such channel\r\n"); return;
        }
        if (!it->second->hasClient(c)) {
            _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_CANNOTSENDTOCHAN " " + c->getNick() + " " + target + " :Cannot send to channel\r\n"); return;
        }
        _broadcastChannel(it->second, msg, c);
    } else {
        // private message to nick
        Client *dest = NULL;
        for (std::map<int,Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it) {
            if (it->second->getNick() == target) { dest = it->second; break; }
        }
        if (!dest) {
            _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NOSUCHNICK " " + c->getNick() + " " + target + " :No such nick\r\n"); return;
        }
        _sendToClient(dest->getFd(), msg);
    }
}

void Server::_cmdKick(Client *c, const std::vector<std::string> &params) {
    if (params.size() < 2) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NEEDMOREPARAMS " KICK :Not enough params\r\n"); return;
    }
    std::map<std::string,Channel*>::iterator cit = _channels.find(params[0]);
    if (cit == _channels.end()) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NOSUCHCHANNEL " " + c->getNick() + " " + params[0] + " :No such channel\r\n"); return;
    }
    Channel *ch = cit->second;
    if (!ch->isOperator(c)) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_CHANOPRIVSNEEDED " " + c->getNick() + " " + params[0] + " :Not a channel operator\r\n"); return;
    }
    // find target
    Client *target = NULL;
    for (std::map<int,Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it)
        if (it->second->getNick() == params[1]) { target = it->second; break; }
    if (!target || !ch->hasClient(target)) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NOTONCHANNEL " " + c->getNick() + " " + params[0] + " :User not on channel\r\n"); return;
    }
    std::string reason = params.size() > 2 ? params[2] : c->getNick();
    std::string msg = ":" + c->getPrefix() + " KICK " + params[0] + " " + params[1] + " :" + reason + "\r\n";
    _broadcastChannel(ch, msg);
    _sendToClient(target->getFd(), msg);
    ch->removeClient(target);
}

void Server::_cmdInvite(Client *c, const std::vector<std::string> &params) {
    if (params.size() < 2) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NEEDMOREPARAMS " INVITE :Not enough params\r\n"); return;
    }
    std::map<std::string,Channel*>::iterator cit = _channels.find(params[1]);
    if (cit == _channels.end()) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NOSUCHCHANNEL " " + c->getNick() + " " + params[1] + " :No such channel\r\n"); return;
    }
    Channel *ch = cit->second;
    if (!ch->hasClient(c)) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NOTONCHANNEL " " + c->getNick() + " " + params[1] + " :Not on channel\r\n"); return;
    }
    if (!ch->isOperator(c)) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_CHANOPRIVSNEEDED " " + c->getNick() + " " + params[1] + " :Not operator\r\n"); return;
    }
    Client *target = NULL;
    for (std::map<int,Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it)
        if (it->second->getNick() == params[0]) { target = it->second; break; }
    if (!target) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NOSUCHNICK " " + c->getNick() + " " + params[0] + " :No such nick\r\n"); return;
    }
    ch->addInvite(target);
    _sendToClient(c->getFd(), ":" SERVER_NAME " " RPL_INVITING " " + c->getNick() + " " + params[0] + " " + params[1] + "\r\n");
    _sendToClient(target->getFd(), ":" + c->getPrefix() + " INVITE " + params[0] + " :" + params[1] + "\r\n");
}

void Server::_cmdTopic(Client *c, const std::vector<std::string> &params) {
    if (params.empty()) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NEEDMOREPARAMS " TOPIC :Not enough params\r\n"); return;
    }
    std::map<std::string,Channel*>::iterator cit = _channels.find(params[0]);
    if (cit == _channels.end()) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NOSUCHCHANNEL " " + c->getNick() + " " + params[0] + " :No such channel\r\n"); return;
    }
    Channel *ch = cit->second;
    if (!ch->hasClient(c)) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NOTONCHANNEL " " + c->getNick() + " " + params[0] + " :Not on channel\r\n"); return;
    }
    if (params.size() == 1) {
        // view topic
        if (ch->getTopic().empty())
            _sendToClient(c->getFd(), ":" SERVER_NAME " " RPL_NOTOPIC " " + c->getNick() + " " + params[0] + " :No topic\r\n");
        else
            _sendToClient(c->getFd(), ":" SERVER_NAME " " RPL_TOPIC " " + c->getNick() + " " + params[0] + " :" + ch->getTopic() + "\r\n");
        return;
    }
    if (ch->isTopicRestricted() && !ch->isOperator(c)) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_CHANOPRIVSNEEDED " " + c->getNick() + " " + params[0] + " :Not operator\r\n"); return;
    }
    ch->setTopic(params[1]);
    std::string msg = ":" + c->getPrefix() + " TOPIC " + params[0] + " :" + params[1] + "\r\n";
    _broadcastChannel(ch, msg);
    _sendToClient(c->getFd(), msg);
}

void Server::_cmdMode(Client *c, const std::vector<std::string> &params) {
    if (params.empty()) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_NEEDMOREPARAMS " MODE :Not enough params\r\n"); return;
    }
    std::map<std::string,Channel*>::iterator cit = _channels.find(params[0]);
    if (cit == _channels.end()) return;
    Channel *ch = cit->second;
    if (!ch->isOperator(c)) {
        _sendToClient(c->getFd(), ":" SERVER_NAME " " ERR_CHANOPRIVSNEEDED " " + c->getNick() + " " + params[0] + " :Not operator\r\n"); return;
    }
    if (params.size() < 2) return;

    const std::string &modeStr = params[1];
    bool adding = true;
    size_t argIdx = 2;

    for (size_t i = 0; i < modeStr.size(); ++i) {
        char m = modeStr[i];
        if (m == '+') { adding = true; continue; }
        if (m == '-') { adding = false; continue; }

        if (m == 'i') ch->setInviteOnly(adding);
        else if (m == 't') ch->setTopicRestricted(adding);
        else if (m == 'k') {
            if (adding && argIdx < params.size()) ch->setKey(params[argIdx++]);
            else if (!adding) ch->setKey("");
        }
        else if (m == 'l') {
            if (adding && argIdx < params.size()) {
                std::istringstream ss(params[argIdx++]);
                int lim; ss >> lim; ch->setLimit(lim);
            } else if (!adding) ch->setLimit(0);
        }
        else if (m == 'o' && argIdx < params.size()) {
            const std::string &targetNick = params[argIdx++];
            Client *target = NULL;
            for (std::map<int,Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it)
                if (it->second->getNick() == targetNick) { target = it->second; break; }
            if (target && ch->hasClient(target)) {
                if (adding) ch->addOperator(target);
                else ch->removeOperator(target);
            }
        }
    }
    // echo mode change to channel
    std::string msg = ":" + c->getPrefix() + " MODE " + params[0] + " " + modeStr + "\r\n";
    _broadcastChannel(ch, msg);
    _sendToClient(c->getFd(), msg);
}

// _tryRegister forward declaration fix: move to header or define before usage
// (already defined above inline in _cmdNick/_cmdUser)