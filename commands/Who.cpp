#include "Commands.hpp"

void cmdWho(Server &s, Client *c, const std::vector<std::string> &param)
{
    if (!param.empty())
    {
        Channel *channel = s.findChannel(param[0]);
        if (channel)
        {
            const std::set<Client *> &members = channel->getClients();
            for (std::set<Client *>::const_iterator it = members.begin(); it != members.end(); ++it)
            {
                std::string flags = channel->isOperator(*it) ? " H@ " : " H ";
                s.sendRaw(c->getFd(),
                        ":" SERVER_NAME " 352 " + c->getNick() + " " +
                            channel->getName() + " " + (*it)->getUser() +
                            " localhost " SERVER_NAME " " + (*it)->getNick() +
                            flags + ":0 " + (*it)->getRealname() + "\r\n");
            }
            s.sendRaw(c->getFd(),
                    ":" SERVER_NAME " 315 " + c->getNick() + " " + param[0] + " :End of WHO\r\n");
        }
    }
}