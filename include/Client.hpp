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
        std::string sendBuf;
        std::string quitMsg;
        ClientState state;
        bool        authenticated;
        bool        closing;

    public:
        Client(int fd);
        ~Client();

        int                getFd()           const { return fd; }
        const std::string &getNick()         const { return nick; }
        const std::string &getUser()         const { return user; }
        const std::string &getRealname()     const { return realname; }
        const std::string &getQuitMsg()      const { return quitMsg; }
        ClientState        getState()        const { return state; }
        bool               isAuthenticated() const { return authenticated; }
        bool               isRegistered()    const { return state == REGISTERED; }
        bool               isClosing()       const { return closing; }
        bool               hasPendingOut()   const { return !sendBuf.empty(); }
        std::string       &getBufferRef()          { return recvBuf; }
        std::string       &getSendRef()            { return sendBuf; }

        void setNick(const std::string &n)      { nick = n; }
        void setUser(const std::string &u)      { user = u; }
        void setRealname(const std::string &r)  { realname = r; }
        void setAuthenticated(bool v)           { authenticated = v; }
        void setState(ClientState s)            { state = s; }
        void setQuitMsg(const std::string &m)   { quitMsg = m; }
        void appendBuffer(const std::string &s) { recvBuf += s; }
        void appendOut(const std::string &s)    { sendBuf += s; }
        void markClose()                        { closing = true; }

        std::string getPrefix() const { return nick + "!" + user + "@localhost"; }
};

#endif
