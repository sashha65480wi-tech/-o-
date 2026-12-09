#include "TcpClient.h"
#include <utility>

TcpClient::TcpClient() = default;
void TcpClient::connect(const std::string& address, unsigned short port) {
    connectTo(address, port);
}
TcpClient::TcpClient(TcpSocket&& socket) : TcpSocket(std::move(socket)) {}
