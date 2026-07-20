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



// the core engine of the server 
void Server::run()
{
    while (n_runing)
    {
        int ret = poll(&_pollfds[0], _pollfds.size(), 100);
        if (ret < 0)
        {
            if (errno == EINTR) continue;
            break;
        }
        for (size_t i = 0; i < _pollfds.size(); ++i)
        {
            if (!(_pollfds[i].revents & POLLIN))
                continue;
            // check wheter its anew connection or incoming data
            if (_pollfds[i].fd == _serverFd)
                _acceptClient();
            else
                _handleClient(_pollfds[i].fd);
        }
    }
    std::cout << "\n[server] shutdown\n";
}

void Server::_acceptClient()
{
    sockaddr_in addr;
    socklen_t   len = sizeof(addr);

    int fd = accept(_serverFd, (sockaddr *)&addr, &len);
    if (fd < 0)
        return;

    fcntl(fd, F_SETFL, O_NONBLOCK);
    _clients[fd] = new Client(fd);

    pollfd pfd = { fd, POLLIN, 0 };
    _pollfds.push_back(pfd);

    std::cout << "[Server] Connection ACCEPTED on socket fd " << fd << "\n";
}

void Server::_handleClient(int fd)
{
    char buf[512];
    int  n = recv(fd, buf, sizeof(buf) - 1, 0);
    if (n <= 0) {
        _removeClient(fd);
        return;
    }

    Client      *c    = _clients[fd];
    std::string &rbuf = c->getBufferRef();

    c->appendBuffer(std::string(buf, n));

    size_t pos;
    while ((pos = rbuf.find('\n')) != std::string::npos)
    {
        std::string line = rbuf.substr(0, pos);
        rbuf.erase(0, pos + 1);
        if (!line.empty())
            _dispatch(c, Parser::parse(line));
    }
}


