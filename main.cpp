#include "Server.hpp"
#include <iostream>
#include <cstdlib>


bool isAllDigits(const std::string &str) {
    if (str.empty())
        return false;
    for (size_t i = 0; i < str.length(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(str[i])))
            return false;
    }
    return true;
}


int main(int argc, char **argv) {
    if (argc != 3) {
        std::cerr << "Usage: ./ircserv <port> <password>\n";
        return 1;
    }

    if (!isAllDigits(argv[1])) {
        std::cerr << "Error: invalid port\n";
        return 1;
    }

    int port = std::atoi(argv[1]);
    if (port <= 0 || port > 65535) {
        std::cerr << "Error: invalid port\n";
        return 1;
    }

    try {
        Server server(port, argv[2]);
        server.run();
    } catch (const std::exception &e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
