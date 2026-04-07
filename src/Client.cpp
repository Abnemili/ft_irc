#include "Client.hpp"

Client::Client(int fd)
    : _fd(fd), _nick("*"), _user(""), _realname(""),
      _state(HANDSHAKE), _authenticated(false) {}

Client::~Client() {}