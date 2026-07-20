#ifndef CLIENT_HPP
#define CLIENT_HPP
#include <string>

enum ClientState { 
    HANDSHAKE,
    REGISTERED
};

class Client {
    private:
        int         _fd;        // the uniq sokcet fd - and how the server talks to them 
        std::string _nick;      // unique for each user/client for human readable not fds
        std::string _user;      // can be dupliated between users
        std::string _realname;

        std::string _recvBuf;      // store the incoming/chunks of data from the accept
        ClientState _state;
        bool        _authenticated;

    public:
        Client(int fd);
        ~Client();

        int                getFd()        const { return _fd; }
        const std::string &getNick()      const { return _nick; }
        const std::string &getUser()      const { return _user; }
        const std::string &getRealname()  const { return _realname; }
        ClientState        getState()     const { return _state; }
        bool               isAuthenticated() const { return _authenticated; }
        bool               isRegistered()    const { return _state == REGISTERED; }
        std::string       &getBufferRef()    { return _recvBuf; }

        void setNick(const std::string &n)      { _nick = n; }
        void setUser(const std::string &u)      { _user = u; }
        void setRealname(const std::string &r)  { _realname = r; }
        void setAuthenticated(bool v)           { _authenticated = v; }
        void setState(ClientState s)            { _state = s; }
        void appendBuffer(const std::string &s) { _recvBuf += s; }

        std::string getPrefix() const { return _nick + "!" + _user + "@localhost"; }

};

#endif

/// understanding the header clienst fil
// sudo apt install \r\n
//clinet(send() -> recv() socket() ...... tcp) server 