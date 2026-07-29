#include "Client.hpp"

Client::Client(int fd)
    : fd(fd), nick("*"), user(""), realname(""),
      recvBuf(""), sendBuf(""), quitMsg("Client exited"),
      state(HANDSHAKE), authenticated(false), closing(false) {}

Client::~Client() {}
