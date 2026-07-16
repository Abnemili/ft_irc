#ifndef CLIENT_HPP
#define CLIENT_HPP
#include <string>

enum ClientState { HANDSHAKE, REGISTERED };

class Client {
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

private:
    int         _fd;
    std::string _nick;
    std::string _user;
    std::string _realname;
    std::string _recvBuf;
    ClientState _state;
    bool        _authenticated;
};

#endif