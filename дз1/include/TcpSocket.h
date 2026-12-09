#pragma once

#include <memory>
#include <string>

// Базовый RAII-класс. Низкоуровневый дескриптор сокета скрыт в реализации.
class TcpSocket {
public:
    virtual ~TcpSocket();

    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;

    TcpSocket(TcpSocket&& other) noexcept;
    TcpSocket& operator=(TcpSocket&& other) noexcept;

protected:
    TcpSocket();

    void connectTo(const std::string& address, unsigned short port);
    void listenOn(unsigned short port, int backlog = 5);
    TcpSocket acceptSocket();

    void send(const std::string& data);
    std::string receive(std::size_t maxBytes = 4096);
    void close() noexcept;

private:
    struct Impl;
    explicit TcpSocket(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};
