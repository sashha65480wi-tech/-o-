#pragma once

#include <string>
#include <stdexcept>
#include <cstring>

#ifdef _WIN32
    #ifndef NOMINMAX
    #define NOMINMAX
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    using socket_t = SOCKET;
    constexpr socket_t INVALID_SOCKET_VALUE = INVALID_SOCKET;
    inline void close_socket(socket_t s) { if (s != INVALID_SOCKET) closesocket(s); }
    inline std::string socket_error() { return "код ошибки Winsock: " + std::to_string(WSAGetLastError()); }
#else
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <cerrno>
    #include <csignal>
    using socket_t = int;
    constexpr socket_t INVALID_SOCKET_VALUE = -1;
    inline void close_socket(socket_t s) { if (s >= 0) close(s); }
    inline std::string socket_error() { return std::string("ошибка сокета: ") + std::strerror(errno); }
#endif

class SocketRuntime {
public:
    SocketRuntime() {
#ifdef _WIN32
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
            throw std::runtime_error("Не удалось инициализировать Winsock.");
#else
        std::signal(SIGPIPE, SIG_IGN);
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

inline bool send_line(socket_t socket, const std::string& message) {
    const std::string data = message + "\n";
    std::size_t sent = 0;
    while (sent < data.size()) {
#ifdef _WIN32
        int count = ::send(socket, data.data() + sent,
                           static_cast<int>(data.size() - sent), 0);
#else
        ssize_t count = ::send(socket, data.data() + sent, data.size() - sent, 0);
#endif
        if (count <= 0) return false;
        sent += static_cast<std::size_t>(count);
    }
    return true;
}

inline bool receive_line(socket_t socket, std::string& message) {
    message.clear();
    char ch = '\0';
    while (true) {
#ifdef _WIN32
        int count = ::recv(socket, &ch, 1, 0);
#else
        ssize_t count = ::recv(socket, &ch, 1, 0);
#endif
        if (count <= 0) return false;
        if (ch == '\n') break;
        if (ch != '\r') {
            if (message.size() >= 64) return false;
            message += ch;
        }
    }
    return true;
}
