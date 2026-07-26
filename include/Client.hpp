#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>

enum ClientState
{
    HANDSHAKE,
    REGISTERED
};

class Client
{
    private:
        int         fd;
        std::string nick;
        std::string user;
        std::string realname;
        std::string recvBuf;
        ClientState state;
        bool        authenticated;

    public:
        Client(int fd);
        ~Client();

        int                getFd()           const { return fd; }
        const std::string &getNick()         const { return nick; }
        const std::string &getUser()         const { return user; }
        const std::string &getRealname()     const { return realname; }
        ClientState        getState()        const { return state; }
        bool               isAuthenticated() const { return authenticated; }
        bool               isRegistered()    const { return state == REGISTERED; }
        std::string       &getBufferRef()          { return recvBuf; }

        void setNick(const std::string &n)      { nick = n; }
        void setUser(const std::string &u)      { user = u; }
        void setRealname(const std::string &r)  { realname = r; }
        void setAuthenticated(bool v)           { authenticated = v; }
        void setState(ClientState s)            { state = s; }
        void appendBuffer(const std::string &s) { recvBuf += s; }

        std::string getPrefix() const { return nick + "!" + user + "@localhost"; }
};

#endif