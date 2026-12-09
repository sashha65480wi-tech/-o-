#include "TcpClient.h"
#include <iostream>
#include <string>

int main() {
    try {
        TcpClient client;
        client.connect("127.0.0.1", 54000);
        const std::string message = "Hello from TCP client!";
        client.send(message);
        std::cout << "Server response: " << client.receive() << '\n';
        client.close();
    } catch (const std::exception& error) {
        std::cerr << "Client error: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
