#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include "Replies.hpp"
#include <set>

// ─── Lookup helpers ───────────────────────────────────────────────────────────

Channel *Server::getOrCreateChannel(const std::string &name)
{
    if (channels.find(name) == channels.end())
        channels[name] = new Channel(name);
    return channels[name];
}

Channel *Server::findChannel(const std::string &name)
{
    std::map<std::string, Channel *>::iterator it = channels.find(name);
    return it == channels.end() ? NULL : it->second;
}

Client *Server::findByNick(const std::string &nick)
{
    for (std::map<int, Client *>::iterator it = clients.begin(); it != clients.end(); ++it)
        if (it->second->getNick() == nick) return it->second;
    return NULL;
}

std::vector<Channel *> Server::clientChannels(Client *client)
{
    std::vector<Channel *> out;
    for (std::map<std::string, Channel *>::iterator it = channels.begin(); it != channels.end(); ++it)
        if (it->second->hasClient(client)) out.push_back(it->second);
    return out;
}

void Server::removeChannelIfEmpty(const std::string &name)
{
    std::map<std::string, Channel *>::iterator it = channels.find(name);
    if (it != channels.end() && it->second->isEmpty())
    {
        delete it->second;
        channels.erase(it);
    }
}

// ─── Broadcast / Names ────────────────────────────────────────────────────────

void Server::broadcastChannel(Channel *channel, const std::string &msg, Client *exclude)
{
    const std::set<Client *> &members = channel->getClients();
    for (std::set<Client *>::const_iterator it = members.begin(); it != members.end(); ++it)
        if (*it != exclude)
            sendRaw((*it)->getFd(), msg);
}

void Server::sendNames(Client *client, Channel *channel)
{
    std::string list;
    const std::set<Client *> &members = channel->getClients();
    for (std::set<Client *>::const_iterator it = members.begin(); it != members.end(); ++it)
    {
        if (!list.empty()) list += " ";
        if (channel->isOperator(*it)) list += "@";
        list += (*it)->getNick();
    }
    sendNum(client, RPL_NAMREPLY,   "= " + channel->getName() + " :" + list);
    sendNum(client, RPL_ENDOFNAMES, channel->getName() + " :End of /NAMES list");
}

