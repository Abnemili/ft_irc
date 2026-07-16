#include "Channel.hpp"

Channel::Channel(const std::string &_name) : name(_name), topic(""), key(""), limit(0), inviteOnly(false), topicRestriction(false)
{

}

Channel::~Channel()
{

}

bool Channel::hasClient(Client *c) const
{
	if (clients.count(c) != 0)
	{
		return (true);
	}
	return (false);
}

bool Channel::isOperator(Client *c) const
{
	if (operators.count(c) != 0)
	{
		return (true);
	}
	return (false);
}

bool Channel::isInvited(Client *c) const
{
	if (invited.count(c) != 0)
	{
		return (true);
	}
	return (false);
}

void Channel::addClient(Client *c)
{
	clients.insert(c);
}

void Channel::removeClient(Client *c)
{
	clients.erase(c);
	operators.erase(c);
	invited.erase(c);
}

void Channel::addOperator(Client *c)
{
	operators.insert(c);
}

void Channel::removeOperator(Client *c)
{
	operators.erase(c);
}

void Channel::addInvite(Client *c)
{
	invited.insert(c);
}

void Channel::setTopic(const std::string &t)
{
	topic = t;
}

const std::string& Channel::getTopic() const
{
	return (topic);
}

void Channel::setKey(const std::string &t)
{
	key = t;
}

const std::string& Channel::getKey() const
{
	return (key);
}

void Channel::setLimit(int l)
{
	limit = l;
}

int Channel::getLimit() const
{
	return (limit);
}

void Channel::setInviteOnly(bool v)
{
	inviteOnly = v;
}

bool Channel::isInviteOnly() const
{
	return (inviteOnly);
}

void Channel::setTopicRestricted(bool v)
{
	topicRestriction = v;
}

bool Channel::isTopicRestricted() const
{
	return (topicRestriction);
}

bool Channel::isEmpty() const
{
	return (clients.empty());
}

int Channel::clientCount() const
{
	return (static_cast<int>(clients.size()));
}

const std::set<Client*>& Channel::getClients() const
{
	return (clients);
}

const std::string& Channel::getName() const
{
	return (name);
}

void Channel::removeInvite(Client *c)
{
	invited.erase(c);
}