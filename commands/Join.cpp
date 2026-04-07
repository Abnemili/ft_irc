#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include "Replies.hpp"
#include "Commands.hpp"

#include <sstream>

static std::vector<std::string> splitComma(const std::string &s) {
    std::vector<std::string> out; std::string tok;
    for (size_t i=0;i<=s.size();++i){
        if (i==s.size()||s[i]==','){if(!tok.empty()){out.push_back(tok);tok.clear();}}
        else tok+=s[i];
    }
    return out;
}

void cmdJoin(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (p.empty()) { srv.sendNum(c, ERR_NEEDMOREPARAMS, "JOIN :Not enough params"); return; }
    std::vector<std::string> names = splitComma(p[0]);
    std::vector<std::string> keys  = p.size()>1 ? splitComma(p[1]) : std::vector<std::string>();
    for (size_t i=0;i<names.size();++i) {
        const std::string &name = names[i];
        std::string key = i<keys.size() ? keys[i] : "";
        if (name.empty()||(name[0]!='#'&&name[0]!='&')){
            srv.sendNum(c,ERR_NOSUCHCHANNEL,name+" :Invalid channel name"); continue;
        }
        Channel *ch = srv.getOrCreateChannel(name);
        if (ch->isInviteOnly()&&!ch->isInvited(c)){srv.sendNum(c,ERR_INVITEONLYCHAN,name+" :Invite only");continue;}
        if (!ch->getKey().empty()&&ch->getKey()!=key){srv.sendNum(c,ERR_BADCHANNELKEY,name+" :Bad key");continue;}
        if (ch->getLimit()>0&&ch->clientCount()>=ch->getLimit()){srv.sendNum(c,ERR_CHANNELISFULL,name+" :Channel full");continue;}
        if (ch->hasClient(c)) continue;
        ch->addClient(c);
        if (ch->clientCount()==1) ch->addOperator(c);
        std::string joinMsg = ":"+c->getPrefix()+" JOIN :"+name+"\r\n";
        srv.broadcastChannel(ch, joinMsg, c);
        srv.sendRaw(c->getFd(), joinMsg);
        if (!ch->getTopic().empty()) srv.sendNum(c,RPL_TOPIC,name+" :"+ch->getTopic());
        else                         srv.sendNum(c,RPL_NOTOPIC,name+" :No topic is set");
        srv.sendNames(c, ch);
    }
}