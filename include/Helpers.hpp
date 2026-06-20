#pragma once
#include <string>
#include <vector>

class Server;
class Client;
class Channel;

namespace Helpers {

// Builds the IRC numeric "352" WHO reply line for one channel member
std::string formatWhoLine(Client *target, Channel *ch);

// Sends the full WHO reply (one 352 per member + 315 terminator)
void sendWhoReply(Server &srv, Client *requester, Channel *ch, const std::string &channelName);

}