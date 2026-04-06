#pragma once
#include <string>

enum ClientState { HANDSHAKE, REGISTERED };

class Client {
public:
    Client(int fd);
    ~Client();

    int             getFd()       const { return _fd; }
    const std::string &getNick()  const { return _nick; }
    const std::string &getUser()  const { return _user; }
    const std::string &getBuffer()const { return _recvBuf; }
    ClientState     getState()    const { return _state; }
    bool            isAuthenticated() const { return _authenticated; }
    bool            isRegistered()    const { return _state == REGISTERED; }

    void setNick(const std::string &n)  { _nick = n; }
    void setUser(const std::string &u)  { _user = u; }
    void setAuthenticated(bool v)       { _authenticated = v; }
    void setState(ClientState s)        { _state = s; }
    void appendBuffer(const std::string &s) { _recvBuf += s; }
    void clearBuffer()                  { _recvBuf.clear(); }

    // prefix for messages: nick!user@host
    std::string getPrefix() const { return _nick + "!" + _user + "@localhost"; }

private:
    int         _fd;
    std::string _nick;
    std::string _user;
    std::string _recvBuf;
    ClientState _state;
    bool        _authenticated;
};