#include "Parser.hpp"
#include <sstream>
#include <cctype>

Message Parser::parse(const std::string &raw) {
    Message msg;
    std::string line = raw;

    // strip \r
    if (!line.empty() && line[line.size() - 1] == '\r')
        line.erase(line.size() - 1);
    if (line.empty()) return msg;

    size_t pos = 0;

    // optional prefix
    if (line[0] == ':') {
        size_t sp = line.find(' ', 1);
        if (sp == std::string::npos) return msg;
        msg.prefix = line.substr(1, sp - 1);
        pos = sp + 1;
    }

    // skip spaces
    while (pos < line.size() && line[pos] == ' ') ++pos;

    // command
    size_t sp = line.find(' ', pos);
    if (sp == std::string::npos) {
        msg.command = line.substr(pos);
        for (size_t i = 0; i < msg.command.size(); ++i)
            msg.command[i] = toupper(msg.command[i]);
        return msg;
    }
    msg.command = line.substr(pos, sp - pos);
    for (size_t i = 0; i < msg.command.size(); ++i)
        msg.command[i] = toupper(msg.command[i]);
    pos = sp + 1;

    // params
    while (pos < line.size()) {
        while (pos < line.size() && line[pos] == ' ') ++pos;
        if (pos >= line.size()) break;

        if (line[pos] == ':') {
            // trailing — rest of line is one param
            msg.params.push_back(line.substr(pos + 1));
            break;
        }
        size_t next = line.find(' ', pos);
        if (next == std::string::npos) {
            msg.params.push_back(line.substr(pos));
            break;
        }
        msg.params.push_back(line.substr(pos, next - pos));
        pos = next + 1;
    }
    return msg;
}