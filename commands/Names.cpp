#include "Commands.hpp"

void cmdNames(Server &s, Client *c, const std::vector<std::string> &param)
{
    if (!param.empty())
    {
        Channel *channel = s.findChannel(param[0]);
        if (channel)
            s.sendNames(c, channel);
    }
}