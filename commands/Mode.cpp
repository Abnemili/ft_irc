#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"
#include "Replies.hpp"
#include "Commands.hpp"
#include <sstream>

void cmdMode(Server &srv, Client *c, const std::vector<std::string> &p) {
    if (p.empty()) { srv.sendNum(c,ERR_NEEDMOREPARAMS,"MODE :Not enough params"); return; }
    if (p[0][0]!='#'&&p[0][0]!='&') return; // ignore user modes
    Channel *ch = srv.findChannel(p[0]);
    if (!ch) { srv.sendNum(c,ERR_NOSUCHCHANNEL,p[0]+" :No such channel"); return; }
    // query
    if (p.size()==1) {
        std::string modes="+";
        if (ch->isInviteOnly())      modes+="i";
        if (ch->isTopicRestricted()) modes+="t";
        if (!ch->getKey().empty())   modes+="k";
        if (ch->getLimit()>0)        modes+="l";
        srv.sendRaw(c->getFd(),":" SERVER_NAME " 324 "+c->getNick()+" "+p[0]+" "+modes+"\r\n");
        return;
    }
    if (!ch->isOperator(c)){srv.sendNum(c,ERR_CHANOPRIVSNEEDED,p[0]+" :Not a channel operator");return;}
    const std::string &modeStr=p[1];
    bool adding=true; size_t argIdx=2;
    std::string applied, appliedArgs;
    for (size_t i=0;i<modeStr.size();++i){
        char m=modeStr[i];
        if (m=='+'){adding=true;  applied+='+'; continue;}
        if (m=='-'){adding=false; applied+='-'; continue;}
        switch(m){
            case 'i': ch->setInviteOnly(adding);      applied+='i'; break;
            case 't': ch->setTopicRestricted(adding);  applied+='t'; break;
            case 'k':
                if (adding&&argIdx<p.size()){ch->setKey(p[argIdx]);appliedArgs+=" "+p[argIdx++];}
                else if (!adding) ch->setKey("");
                applied+='k'; break;
            case 'l':
                if (adding&&argIdx<p.size()){
                    std::istringstream ss(p[argIdx]); int lim; ss>>lim; ch->setLimit(lim);
                    appliedArgs+=" "+p[argIdx++];
                } else if (!adding) ch->setLimit(0);
                applied+='l'; break;
            case 'o':
                if (argIdx<p.size()){
                    Client *t=srv.findByNick(p[argIdx]);
                    if (t&&ch->hasClient(t)){ adding?ch->addOperator(t):ch->removeOperator(t); appliedArgs+=" "+p[argIdx]; }
                    ++argIdx; applied+='o';
                } break;
        }
    }
    if (applied.size()>1){
        std::string msg=":"+c->getPrefix()+" MODE "+p[0]+" "+applied+appliedArgs+"\r\n";
        srv.broadcastChannel(ch,msg); srv.sendRaw(c->getFd(),msg);
    }
}