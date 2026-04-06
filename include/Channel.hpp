#pragma once
#include <string>
#include <set>

class Client;

class Channel {
public:
    Channel(const std::string &name);
    ~Channel();

    const std::string &getName()  const { return _name; }
    const std::string &getTopic() const { return _topic; }
    const std::string &getKey()   const { return _key; }
    int  getLimit() const { return _limit; }

    bool hasClient(Client *c)   const;
    bool isOperator(Client *c)  const;
    bool isInvited(Client *c)   const;

    void addClient(Client *c);
    void removeClient(Client *c);
    void addOperator(Client *c);
    void removeOperator(Client *c);
    void addInvite(Client *c);

    void setTopic(const std::string &t) { _topic = t; }
    void setKey(const std::string &k)   { _key = k; }
    void setLimit(int l)                { _limit = l; }
    void setInviteOnly(bool v)          { _inviteOnly = v; }
    void setTopicRestricted(bool v)     { _topicRestricted = v; }

    bool isInviteOnly()       const { return _inviteOnly; }
    bool isTopicRestricted()  const { return _topicRestricted; }
    bool isEmpty()            const { return _clients.empty(); }
    int  clientCount()        const { return (int)_clients.size(); }

    const std::set<Client*> &getClients() const { return _clients; }

private:
    std::string     _name;
    std::string     _topic;
    std::string     _key;
    int             _limit;
    bool            _inviteOnly;
    bool            _topicRestricted;
    std::set<Client*> _clients;
    std::set<Client*> _operators;
    std::set<Client*> _invited;
};