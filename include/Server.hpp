#ifndef SERVER_HPP
#define SERVER_HPP

#include <vector>
#include <map>
#include <set>
#include <string>
#include <poll.h>
#include "Client.hpp"
#include "Channel.hpp"
#include "Parser.hpp"

#define SERVER_NAME "ircserv"

/* IRC nicknames and channel names are case-insensitive, so every lookup key
   goes through this first. */
std::string toIrcLower(const std::string &s);

class Server
{
    private:
        int                             port;
        int                             serverFd;
        std::string                     password;
        std::vector<pollfd>             pollfds;
        std::map<int, Client *>         clients;
        std::map<std::string, Channel*> channels;

        void acceptClient();
        void handleClient(int fd);
        void removeClient(int fd);
        void flushClient(int fd);
        void sweepClosing();
        void markClosing(int fd);
        void dispatch(Client *client, const Message &msg);

    public:
        Server(int port, const std::string &password);
        ~Server();
        void run();

        void sendNum(Client *client, const std::string &num, const std::string &rest);
        void sendRaw(int fd, const std::string &msg);
        void tryRegister(Client *client);

        void                   broadcastChannel(Channel *channel, const std::string &msg, Client *exclude = NULL);
        void                   sendNames(Client *client, Channel *channel);
        void                   removeChannelIfEmpty(const std::string &name);
        Channel               *getOrCreateChannel(const std::string &name);
        Channel               *findChannel(const std::string &name);
        Client                *findByNick(const std::string &nick);
        std::vector<Channel *> clientChannels(Client *client);

        const std::string &getPassword() const { return password; }
};

#endif
