#include <iostream>
#include <sys/socket.h>
#include <unistd.h>
#include <sys/socket.h> // For socket(), bind(), setsockopt()
#include <netinet/in.h> // For sockaddr_in, INADDR_ANY, htons()
#include <cstring>      // For memset()
#include <arpa/inet.h>  // Required for inet_ntoa (converts raw IP to text)



int main ( ) {
    
    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        std::cerr << "fail to creat the socket" << std::endl;
        return 1;
    }
    // std::cout << "Success! the socker file discriptor is : " << socket_fd << std::endl;
    // close(socket_fd);
    // return 0;

    int opt = 1;
    if (setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        std::cerr << "setsockopt failed!" << std::endl;
        close(socket_fd);
        return 1;
    }

    struct sockaddr_in address;
    std::memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET; // ipv4
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(6667);


    // bind the socket
    if (bind(socket_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        std::cerr << "bind failed! port 6667 might already be in use" << std::endl;
        close(socket_fd);
        return 1;
    }
    std::cout << "Success! socket bound to port 6667" << std::endl;
    
// 5. Listen (Turning the ringer on!)
    if (listen(socket_fd, 10) < 0) {
        std::cerr << "Listen failed!" << std::endl;
        return 1;
    }

    std::cout << "📢 Socket is officially in LISTEN mode on port 6667!" << std::endl;
    std::cout << "We are NOT calling accept(). The program is just going to hang here." << std::endl;
    std::cout << "Press [Ctrl+C] in this terminal when you want to stop the server." << std::endl;

    // lets add the accept method 
    struct sockaddr_in client_address;
    socklen_t clien_len = sizeof(client_address);
    
    int client_fd  = accept(socket_fd, (struct sockaddr*)&client_address, &clien_len);
    if (client_fd < 0) {
        std::cerr << "accept fail" << std::endl;
        close(socket_fd);
        return 1;
    }

    char* client_ip = inet_ntoa(client_address.sin_addr);
    int client_port = ntohs(client_address.sin_port);

    std::cout << "\n🎉 SUCCESS! A client connected!" << std::endl;
    std::cout << "--------------------------------------" << std::endl;
    std::cout << "Client IP Address       : " << client_ip << std::endl;
    std::cout << "Client Port Number      : " << client_port << std::endl;
    std::cout << "Original Listening FD   : " << socket_fd << " (still open, waiting for next clients)" << std::endl;
    std::cout << "New Client FD           : " << client_fd << " (our private line with this client!)" << std::endl;
    std::cout << "--------------------------------------" << std::endl;

    // Clean up
    std::cout << "Closing client socket and server socket. Goodbye!" << std::endl;
    close(client_fd);
    close(socket_fd);
    return 0;
}

//-> socket()
// what is : AF_INET, SOCK_STREAM
// what happend if we didnt close the sokcet


//->bind()
// do we need a struct for bind() , why
//why clean the adress memset 
// htons() ?

//->listen
// what is the second parametr
// what it dose or add to the process or work flow