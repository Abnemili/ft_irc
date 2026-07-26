#include "Server.hpp"
#include "Parser.hpp"
#include "Replies.hpp"
#include "Commands.hpp"
#include <iostream>
#include <cstring>
#include <cerrno>
#include <unistd.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <csignal>

static bool g_running = true;
static void sigHandler(int) { g_running = false; }

// ─── Constructor / Destructor ─────────────────────────────────────────────────

Server::Server(int serverPort, const std::string &serverPassword)
    : port(serverPort), serverFd(-1), password(serverPassword)
{
    signal(SIGINT,  sigHandler);
    signal(SIGTERM, sigHandler);
    signal(SIGPIPE, SIG_IGN);

    serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd < 0)
        throw std::runtime_error("socket() failed");

    int opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    fcntl(serverFd, F_SETFL, O_NONBLOCK);

    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(port);

    if (bind(serverFd, (sockaddr *)&addr, sizeof(addr)) < 0)
        throw std::runtime_error("bind() failed");
    if (listen(serverFd, SOMAXCONN) < 0)
        throw std::runtime_error("listen() failed");

    pollfd pfd = { serverFd, POLLIN, 0 };
    pollfds.push_back(pfd);

    std::cout << "[server] port " << port << "\n";
}

Server::~Server()
{
    for (std::map<int, Client *>::iterator it = clients.begin(); it != clients.end(); ++it)
        delete it->second;
    for (std::map<std::string, Channel *>::iterator it = channels.begin(); it != channels.end(); ++it)
        delete it->second;
    close(serverFd);
}

// ─── Main loop ────────────────────────────────────────────────────────────────

void Server::run()
{
    while (g_running)
    {
        int ret = poll(&pollfds[0], pollfds.size(), 100);
        if (ret < 0)
        {
            if (errno == EINTR) continue;
            break;
        }
        for (size_t i = 0; i < pollfds.size(); ++i)
        {
            if (!(pollfds[i].revents & POLLIN)) continue;
            if (pollfds[i].fd == serverFd)
                acceptClient();
            else
                handleClient(pollfds[i].fd);
        }
    }
    std::cout << "\n[server] shutdown\n";
}

// ─── Connection management ────────────────────────────────────────────────────

void Server::acceptClient()
{
    sockaddr_in addr;
    socklen_t   len = sizeof(addr);

    int fd = accept(serverFd, (sockaddr *)&addr, &len);
    if (fd < 0) return;

    fcntl(fd, F_SETFL, O_NONBLOCK);
    clients[fd] = new Client(fd);

    pollfd pfd = { fd, POLLIN, 0 };
    pollfds.push_back(pfd);

    std::cout << "[+] fd=" << fd << "\n";
}

void Server::removeClient(int fd)
{
    std::map<int, Client *>::iterator ci = clients.find(fd);
    if (ci == clients.end()) return;

    Client *client = ci->second;

    for (std::map<std::string, Channel *>::iterator it = channels.begin(); it != channels.end();)
    {
        Channel *channel = it->second;
        if (channel->hasClient(client))
        {
            broadcastChannel(channel, ":" + client->getPrefix() + " QUIT :disconnected\r\n", client);
            channel->removeClient(client);
        }
        if (channel->isEmpty()) { delete channel; channels.erase(it++); }
        else                    ++it;
    }

    for (size_t i = 0; i < pollfds.size(); ++i)
    {
        if (pollfds[i].fd == fd)
        {
            pollfds.erase(pollfds.begin() + i);
            break;
        }
    }

    close(fd);
    delete client;
    clients.erase(ci);
    std::cout << "[-] fd=" << fd << "\n";
}

void Server::handleClient(int fd)
{
    char buf[512];
    int  n = recv(fd, buf, sizeof(buf) - 1, 0);
    if (n <= 0) { removeClient(fd); return; }

    Client      *client = clients[fd];
    std::string &rbuf   = client->getBufferRef();

    client->appendBuffer(std::string(buf, n));

    size_t pos;
    while ((pos = rbuf.find('\n')) != std::string::npos)
    {
        std::string line = rbuf.substr(0, pos);
        rbuf.erase(0, pos + 1);
        if (!line.empty())
            dispatch(client, Parser::parse(line));
    }
}

// ─── Dispatch ─────────────────────────────────────────────────────────────────

void Server::dispatch(Client *client, const Message &msg)
{
    if (msg.command.empty()) return;

    std::cout << "[fd=" << client->getFd() << "] " << msg.command;
    for (size_t i = 0; i < msg.params.size(); ++i)
        std::cout << " " << msg.params[i];
    std::cout << "\n";

    const std::string              &cmd    = msg.command;
    const std::vector<std::string> &params = msg.params;

    // pre-registration commands
    if (cmd == "PASS") { cmdPass(*this, client, params); return; }
    if (cmd == "NICK") { cmdNick(*this, client, params); return; }
    if (cmd == "USER") { cmdUser(*this, client, params); return; }
    if (cmd == "PONG") return;
    if (cmd == "QUIT")
    {
        sendRaw(client->getFd(), "ERROR :Closing\r\n");
        removeClient(client->getFd());
        return;
    }
    if (cmd == "PING")
    {
        std::string token = params.empty() ? std::string(SERVER_NAME) : params[0];
        sendRaw(client->getFd(), ":" SERVER_NAME " PONG " SERVER_NAME " :" + token + "\r\n");
        return;
    }

    // registration gate
    if (!client->isRegistered())
    {
        sendNum(client, ERR_NOTREGISTERED, "* :You have not registered");
        return;
    }

    // registered-only commands
    if      (cmd == "JOIN")    cmdJoin(*this, client, params);
    else if (cmd == "PART")    cmdPart(*this, client, params);
    else if (cmd == "PRIVMSG") cmdPrivmsg(*this, client, params);
    else if (cmd == "NOTICE")  cmdPrivmsg(*this, client, params);
    else if (cmd == "KICK")    cmdKick(*this, client, params);
    else if (cmd == "INVITE")  cmdInvite(*this, client, params);
    else if (cmd == "TOPIC")   cmdTopic(*this, client, params);
    else if (cmd == "MODE")    cmdMode(*this, client, params);
    else if (cmd == "NAMES")
    {
        if (!params.empty())
        {
            Channel *channel = findChannel(params[0]);
            if (channel) sendNames(client, channel);
        }
    }
    else if (cmd == "WHO")
    {
        if (!params.empty())
        {
            Channel *channel = findChannel(params[0]);
            if (channel)
            {
                const std::set<Client *> &members = channel->getClients();
                for (std::set<Client *>::const_iterator it = members.begin(); it != members.end(); ++it)
                {
                    std::string flags = channel->isOperator(*it) ? " H@ " : " H ";
                    sendRaw(client->getFd(),
                        ":" SERVER_NAME " 352 " + client->getNick() + " " +
                        channel->getName() + " " + (*it)->getUser() +
                        " localhost " SERVER_NAME " " + (*it)->getNick() +
                        flags + ":0 " + (*it)->getRealname() + "\r\n");
                }
                sendRaw(client->getFd(),
                    ":" SERVER_NAME " 315 " + client->getNick() + " " + params[0] + " :End of WHO\r\n");
            }
        }
    }
    else
        sendNum(client, ERR_UNKNOWNCOMMAND, client->getNick() + " " + cmd + " :Unknown command");
}

// ─── Helpers ──────────────────────────────────────────────────────────────────

void Server::sendNum(Client *client, const std::string &num, const std::string &rest)
{
    std::string msg = ":" SERVER_NAME " " + num + " " + client->getNick() + " " + rest + "\r\n";
    ::send(client->getFd(), msg.c_str(), msg.size(), 0);
}

void Server::sendRaw(int fd, const std::string &msg)
{
    ::send(fd, msg.c_str(), msg.size(), 0);
}



void Server::tryRegister(Client *client)
{
    if (client->isRegistered() || !client->isAuthenticated()) return;
    if (client->getNick() == "*" || client->getUser().empty()) return;

    client->setState(REGISTERED);
    sendNum(client, RPL_WELCOME,  ":Welcome to the IRC Network " + client->getPrefix());
    sendNum(client, RPL_YOURHOST, ":Your host is " SERVER_NAME);
}
