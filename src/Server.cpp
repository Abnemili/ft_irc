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

// Longest we let an unterminated line grow before dropping the peer.
#define MAX_LINE 4096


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


void Server::run()
{
	while (g_running)
	{
		// Only ask for POLLOUT while a client still has queued output, so we
		// never write to a socket that poll() has not declared writable.
		for (size_t i = 0; i < pollfds.size(); ++i)
		{
			pollfds[i].events  = POLLIN;
			pollfds[i].revents = 0;
			if (pollfds[i].fd == serverFd) continue;
			std::map<int, Client *>::iterator it = clients.find(pollfds[i].fd);
			if (it != clients.end() && it->second->hasPendingOut())
				pollfds[i].events |= POLLOUT;
		}

		int ret = poll(&pollfds[0], pollfds.size(), 100);
		if (ret < 0)
		{
			if (errno == EINTR) continue;
			break;
		}
		// Clients are never destroyed inside this loop: they are only flagged,
		// then reaped by sweepClosing() once the indices no longer matter.
		for (size_t i = 0; i < pollfds.size(); ++i)
		{
			short revents = pollfds[i].revents;
			int   fd      = pollfds[i].fd;
			if (!revents) continue;
			if (fd == serverFd)
			{
				if (revents & POLLIN) acceptClient();
				continue;
			}
			if (revents & POLLOUT) flushClient(fd);
			if (revents & POLLIN)  handleClient(fd);
			if (revents & (POLLERR | POLLHUP | POLLNVAL)) markClosing(fd);
		}
		sweepClosing();
	}
	std::cout << "\n[server] shutdown\n";
}


void Server::acceptClient()
{
	sockaddr_in addr;
	socklen_t   len = sizeof(addr);

	std::memset(&addr, 0, sizeof(addr));
	int fd = accept(serverFd, (sockaddr *)&addr, &len);
	if (fd < 0) return;

	fcntl(fd, F_SETFL, O_NONBLOCK);
	clients[fd] = new Client(fd);

	pollfd pfd = { fd, POLLIN, 0 };
	pollfds.push_back(pfd);

	std::cout << "[+] fd=" << fd << "\n";
}

void Server::markClosing(int fd)
{
	std::map<int, Client *>::iterator it = clients.find(fd);
	if (it != clients.end()) it->second->markClose();
}

// One send() per POLLOUT event: whatever is left goes out on the next one, so
// a short write is never mistaken for an error (and errno is never inspected).
void Server::flushClient(int fd)
{
	std::map<int, Client *>::iterator it = clients.find(fd);
	if (it == clients.end()) return;

	Client      *client = it->second;
	std::string &out    = client->getSendRef();
	if (out.empty()) return;

	int n = ::send(fd, out.c_str(), out.size(), 0);
	if (n <= 0) { client->markClose(); return; }
	out.erase(0, n);
}

void Server::sweepClosing()
{
	bool again = true;
	while (again)
	{
		again = false;
		for (std::map<int, Client *>::iterator it = clients.begin(); it != clients.end(); ++it)
		{
			if (!it->second->isClosing()) continue;
			removeClient(it->first);
			again = true;   // removeClient invalidated the iterator
			break;
		}
	}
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
			channel->removeClient(client);
			broadcastChannel(channel, ":" + client->getPrefix() + " QUIT :" + client->getQuitMsg() + "\r\n");
		}
		if (channel->isEmpty()) { delete channel; channels.erase(it++); }
		else                    ++it;
	}

	// Best effort: push anything still queued (ERROR :..., numerics) before the
	// socket goes away.
	std::string &out = client->getSendRef();
	if (!out.empty())
		::send(fd, out.c_str(), out.size(), 0);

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
	std::map<int, Client *>::iterator ci = clients.find(fd);
	if (ci == clients.end()) return;
	Client *client = ci->second;

	char buf[512];
	int  n = recv(fd, buf, sizeof(buf), 0);
	if (n <= 0) { client->markClose(); return; }

	std::string &rbuf = client->getBufferRef();
	client->appendBuffer(std::string(buf, n));

	size_t pos;
	while (!client->isClosing() && (pos = rbuf.find('\n')) != std::string::npos)
	{
		std::string line = rbuf.substr(0, pos);
		rbuf.erase(0, pos + 1);
		if (!line.empty())
			dispatch(client, Parser::parse(line));
	}
	// A peer that never sends a newline must not grow the buffer forever.
	if (rbuf.size() > MAX_LINE)
	{
		rbuf.clear();
		sendRaw(fd, "ERROR :Input line too long\r\n");
		client->markClose();
	}
}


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
	if (cmd == "CAP")  return;          // we advertise nothing; stay silent
	if (cmd == "PASS") { cmdPass(*this, client, params); return; }
	if (cmd == "NICK") { cmdNick(*this, client, params); return; }
	if (cmd == "USER") { cmdUser(*this, client, params); return; }
	if (cmd == "PONG") return;
	if (cmd == "QUIT")
	{
		if (!params.empty()) client->setQuitMsg(params[0]);
		sendRaw(client->getFd(), "ERROR :Closing link\r\n");
		client->markClose();            // reaped by sweepClosing(), not here
		return;
	}
	if (cmd == "PING")
	{
		std::string token = params.empty() ? std::string(SERVER_NAME) : params[0];
		sendRaw(client->getFd(), ":" SERVER_NAME " PONG " SERVER_NAME " :" + token + "\r\n");
		return;
	}

	if (!client->isRegistered())
	{
		sendNum(client, ERR_NOTREGISTERED, ":You have not registered");
		return;
	}

	// registered-only commands
	if      (cmd == "JOIN")    cmdJoin(*this, client, params);
	else if (cmd == "PART")    cmdPart(*this, client, params);
	else if (cmd == "PRIVMSG") cmdPrivmsg(*this, client, params);
	else if (cmd == "NOTICE")  cmdNotice(*this, client, params);
	else if (cmd == "KICK")    cmdKick(*this, client, params);
	else if (cmd == "INVITE")  cmdInvite(*this, client, params);
	else if (cmd == "TOPIC")   cmdTopic(*this, client, params);
	else if (cmd == "MODE")    cmdMode(*this, client, params);
	else if (cmd == "NAMES")   cmdNames(*this, client, params);
	else if (cmd == "WHO")     cmdWho(*this, client, params);
	else
		sendNum(client, ERR_UNKNOWNCOMMAND, cmd + " :Unknown command");
}


void Server::sendNum(Client *client, const std::string &num, const std::string &rest)
{
	sendRaw(client->getFd(), ":" SERVER_NAME " " + num + " " + client->getNick() + " " + rest + "\r\n");
}

// Queue only: the actual write happens from flushClient() once poll() says the
// socket is writable.
void Server::sendRaw(int fd, const std::string &msg)
{
	std::map<int, Client *>::iterator it = clients.find(fd);
	if (it == clients.end()) return;
	it->second->appendOut(msg);
}



void Server::tryRegister(Client *client)
{
	if (client->isRegistered()) return;
	if (client->getNick() == "*" || client->getUser().empty()) return;

	// Nick and user are in place; without a good password this connection is
	// over instead of silently hanging forever.
	if (!client->isAuthenticated())
	{
		sendNum(client, ERR_PASSWDMISMATCH, ":Password incorrect");
		sendRaw(client->getFd(), "ERROR :Access denied - bad password\r\n");
		client->markClose();
		return;
	}

	client->setState(REGISTERED);
	sendNum(client, RPL_WELCOME,  ":Welcome to the IRC Network " + client->getPrefix());
	sendNum(client, RPL_YOURHOST, ":Your host is " SERVER_NAME);
	sendNum(client, RPL_MYINFO,   SERVER_NAME " 1.0 o itkol");
}
