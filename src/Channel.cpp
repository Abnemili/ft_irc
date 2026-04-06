#include "Channel.hpp"
#include "Client.hpp"

Channel::Channel(const std::string &name)
    : _name(name), _topic(""), _key(""), _limit(0),
      _inviteOnly(false), _topicRestricted(false)
{}

Channel::~Channel() {}

bool Channel::hasClient(Client *c)  const { return _clients.count(c); }
bool Channel::isOperator(Client *c) const { return _operators.count(c); }
bool Channel::isInvited(Client *c)  const { return _invited.count(c); }

void Channel::addClient(Client *c)    { _clients.insert(c); }
void Channel::removeClient(Client *c) {
    _clients.erase(c);
    _operators.erase(c);
    _invited.erase(c);
}
void Channel::addOperator(Client *c)    { _operators.insert(c); }
void Channel::removeOperator(Client *c) { _operators.erase(c); }
void Channel::addInvite(Client *c)      { _invited.insert(c); }