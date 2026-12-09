#pragma once

#include <cstdint>
#include <string>
#include <stdexcept>
#include <cstddef>

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    using Socket = SOCKET;
    constexpr Socket INVALID_SOCKET_VALUE = INVALID_SOCKET;
    inline void closeSocket(Socket s) { closesocket(s); }
#else
    #include <arpa/inet.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <unistd.h>
    using Socket = int;
    constexpr Socket INVALID_SOCKET_VALUE = -1;
    inline void closeSocket(Socket s) { close(s); }
#endif

class SocketRuntime {
public:
    SocketRuntime() {
#ifdef _WIN32
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
            throw std::runtime_error("Не удалось инициализировать Winsock");
#endif
    }
    ~SocketRuntime() {
#ifdef _WIN32
        WSACleanup();
#endif
    }
    SocketRuntime(const SocketRuntime&) = delete;
    SocketRuntime& operator=(const SocketRuntime&) = delete;
};

inline bool sendAll(Socket s, const char* data, std::size_t size) {
    std::size_t sent = 0;
    while (sent < size) {
#ifdef _WIN32
        int n = send(s, data + sent, static_cast<int>(size - sent), 0);
#else
        ssize_t n = send(s, data + sent, size - sent, 0);
#endif
        if (n <= 0) return false;
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

inline bool recvAll(Socket s, char* data, std::size_t size) {
    std::size_t received = 0;
    while (received < size) {
#ifdef _WIN32
        int n = recv(s, data + received, static_cast<int>(size - received), 0);
#else
        ssize_t n = recv(s, data + received, size - received, 0);
#endif
        if (n <= 0) return false;
        received += static_cast<std::size_t>(n);
    }
    return true;
}
