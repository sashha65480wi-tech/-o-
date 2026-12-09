#pragma once

#include "TcpSocket.h"
#include "TcpClient.h"

class TcpServer : private TcpSocket {
public:
    TcpServer();
    void start(unsigned short port, int backlog = 5);
    TcpClient acceptClient();
    using TcpSocket::close;
};
