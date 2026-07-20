#ifndef CHANNEL_HPP
#define CHANNEL_HPP

#include <string>
#include <set>

class Client;

// understanding chanle


class Channel
{
	private :
		std::string name;
		std::string topic;
		std::string key;
		int	limit;
		bool inviteOnly;
		bool topicRestriction;
		std::set<Client*> clients;
		std::set<Client*> operators;
		std::set<Client*> invited;
	public :
		Channel(const std::string &name);
		~Channel();
		bool hasClient(Client *c) const;
		bool isOperator(Client *c) const;
		bool isInvited(Client *c) const;
		void addClient(Client *c);
		void removeClient(Client *c);
		void addOperator(Client *c);
		void removeOperator(Client *c);
		void addInvite(Client *c);
		void removeInvite(Client *c);
		const std::string &getName() const;
		void setTopic(const std::string &t);
		const std::string &getTopic() const;
		void setKey(const std::string &k);
		const std::string &getKey() const;
		void setLimit(int l);
		int getLimit() const;
		void setInviteOnly(bool v);
		bool isInviteOnly() const;
		void setTopicRestricted(bool v);
		bool isTopicRestricted() const;
		bool isEmpty() const;
		int clientCount() const;
		const std::set<Client*> &getClients() const;
};

#endif