#include "Server.hpp"
#include <iostream>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <csignal>


// globale variable controling whether the network loop keeps runing or not 
static bool n_runing  = true;
static void sigHandler(int signum) {
    (void) signum; // mute this currenty
    n_runing = false; // this turn off the switch to stop our loop
}

// the constructor
Server::Server(int port, const std::string &password) 
    : _port(port), _serverFd(-1), _password(password)
{
    signal(SIGINT, sigHandler);  //ctrl+c
    signal(SIGTERM, sigHandler);  //termination comand !!!!
    signal(SIGPIPE, SIG_IGN);  //termination comand !!!!

    // 2. the socker req a net communications line from the os kernel
    _serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (_serverFd < 0){
        throw std::runtime_error("socket() failed");
    }

    int opt = 1;
    setsockopt(_serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    fcntl(_serverFd, F_SETFL, O_NONBLOCK); // setting the non blocking system

    // fill out  the address card configuiration structure
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family         = AF_INET;
    addr.sin_addr.s_addr    = INADDR_ANY;
    addr.sin_port    = htons(_port);

    // bind() tie our server file descpitor to the port config
    if (bind(_serverFd, (struct sockaddr *) &addr, sizeof(addr)) < 0) {
        throw std::runtime_error("bind() faild");
    }
    
    // listen() - Open the incoming client connection backlog queue
    if (listen(_serverFd, SOMAXCONN) < 0) {
        throw std::runtime_error("listen faild");
    }


    // put the master socket on the poll watchdog checklist
    pollfd pfd = {_serverFd, POLLIN, 0};
    _pollfds.push_back(pfd);

    std::cout << "[Server] Online, Listening On port" << _port << std::endl;

}

// disctuctor 
Server::~Server() {

    // loop trough and delet all dynamic allocated client objects
    for (std::map<int, Client *>::iterator it = _clients.begin(); it != _clients.end(); ++it) {
        close(it->first);
        delete(it->second);
    }
    _clients.clear(); // empty the clients dictionalry map 

    // loop trough and delet the dynamic allocated channel rooms
    for (std::map<std::string, Channel*>::iterator it = _channels.begin(); it !=  _channels.end();  ++it) {
        delete(it->second); // free the heap memory allocated for channel object
    }

    // closing the (if was opened ) master socket 
    if (_serverFd >= 0) {
        close (_serverFd);
    }

    std::cout << "[Server] Offline, All resources cleared cleanly" << std::endl;
}