#include "TcpServer.h"
#include <iostream>
#include <string>

int main() {
    try {
        TcpServer server;
        server.start(54000);
        std::cout << "Server is listening on port 54000...\n";
        TcpClient client = server.acceptClient();
        std::cout << "Client connected. Waiting for message...\n";
        const std::string message = client.receive();
        std::cout << "Client: " << message << '\n';
        client.send("Message received by server: " + message);
        client.close();
    } catch (const std::exception& error) {
        std::cerr << "Server error: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
