#include "Helpers.hpp"
#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include <set>

namespace Helpers {

// Builds just the "352 <chan> <user> <host> <server> <nick> <flags> :<hops> <real>" tail
std::string formatWhoLine(Client *target, Channel *ch) {
    std::string flags = ch->isOperator(target) ? "H@" : "H";
    return ch->getName() + " " + target->getUser() + " localhost " SERVER_NAME " " +
           target->getNick() + " " + flags + " :0 " + target->getRealname();
}

void sendWhoReply(Server &srv, Client *requester, Channel *ch, const std::string &channelName) {
    const std::set<Client *> &members = ch->getClients();
    for (std::set<Client *>::const_iterator it = members.begin(); it != members.end(); ++it) {
        std::string line = ":" SERVER_NAME " 352 " + requester->getNick() + " " +
                            formatWhoLine(*it, ch) + "\r\n";
        srv.sendRaw(requester->getFd(), line);
    }
    srv.sendRaw(requester->getFd(),
        ":" SERVER_NAME " 315 " + requester->getNick() + " " + channelName + " :End of WHO\r\n");
}

}