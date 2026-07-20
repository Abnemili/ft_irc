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

class Server {
    private:
        int                             _port;
        int                             _serverFd;
        std::string                     _password;
        std::vector<pollfd>             _pollfds;
        std::map<int, Client *>         _clients;
        std::map<std::string, Channel*> _channels;
    
        void _acceptClient();
        void _handleClient(int fd);
        void _removeClient(int fd);
        void _dispatch(Client *c, const Message &msg);


    public:
        Server(int port, const std::string &password);
        ~Server();
        void run();

        // Public helpers used by command files
        void    sendNum(Client *c, const std::string &num, const std::string &rest);
        void    sendRaw(int fd, const std::string &msg);
        void    broadcastChannel(Channel *ch, const std::string &msg, Client *exclude = NULL);
        void    sendNames(Client *c, Channel *ch);
        void    tryRegister(Client *c);

        Channel *getOrCreateChannel(const std::string &name);
        Channel *findChannel(const std::string &name);
        Client  *findByNick(const std::string &nick);
        std::vector<Channel *> clientChannels(Client *c);

        const std::string &getPassword() const { return _password; }

};

#endif