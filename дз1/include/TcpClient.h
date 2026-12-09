#pragma once

#include "TcpSocket.h"

class TcpServer;

class TcpClient : private TcpSocket {
public:
    TcpClient();
    void connect(const std::string& address, unsigned short port);

    // Клиентское соединение двунаправленное: клиент может отправлять и получать.
    using TcpSocket::send;
    using TcpSocket::receive;
    using TcpSocket::close;

private:
    explicit TcpClient(TcpSocket&& socket);
    friend class TcpServer;
};
