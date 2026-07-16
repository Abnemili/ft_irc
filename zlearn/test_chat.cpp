#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <cstring>

int main() {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in address;
    std::memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(6667);

    bind(server_fd, (struct sockaddr*)&address, sizeof(address));
    listen(server_fd, 10);

    std::cout << "📢 Server running! Connect using: nc 127.0.0.1 6667" << std::endl;

    struct sockaddr_in client_address;
    socklen_t client_len = sizeof(client_address);
    int client_fd = accept(server_fd, (struct sockaddr*)&client_address, &client_len);
    
    std::cout << "⚡ Client connected! Waiting for a message..." << std::endl;

    // --- 1. RECV STEP ---
    char buffer[1024];
    std::memset(buffer, 0, sizeof(buffer)); // Zero-out the buffer

    // Wait and read the incoming message
    ssize_t bytes_received = recv(client_fd, buffer, sizeof(buffer) - 1, 0);

    if (bytes_received > 0) {
        std::cout << "📩 Received " << bytes_received << " bytes: \"" << buffer << "\"" << std::endl;

        // --- 2. SEND STEP ---
        std::string reply = "Message received! Goodbye.\r\n";
        send(client_fd, reply.c_str(), reply.length(), 0);
        std::cout << "📤 Reply sent to client." << std::endl;
    } 
    else if (bytes_received == 0) {
        std::cout << "🔌 Client disconnected before sending data." << std::endl;
    } 
    else {
        std::cerr << "❌ recv() failed!" << std::endl;
    }

    close(client_fd);
    close(server_fd);
    return 0;
}