#include "Client.hpp"

Client::Client(int fd)
    : fd(fd), nick("*"), user(""), realname(""),
      state(HANDSHAKE), authenticated(false) {}

Client::~Client() {}