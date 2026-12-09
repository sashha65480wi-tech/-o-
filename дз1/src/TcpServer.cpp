#include "TcpServer.h"
#include <utility>

TcpServer::TcpServer() = default;
void TcpServer::start(unsigned short port, int backlog) {
    listenOn(port, backlog);
}
TcpClient TcpServer::acceptClient() {
    return TcpClient(acceptSocket());
}
