#include "TcpSocket.h"

#include <stdexcept>
#include <utility>
#include <algorithm>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#endif

namespace {
#ifdef _WIN32
using NativeSocket = SOCKET;
constexpr NativeSocket InvalidSocket = INVALID_SOCKET;
class NetworkRuntime {
public:
    NetworkRuntime() {
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
            throw std::runtime_error("WSAStartup failed");
    }
    ~NetworkRuntime() { WSACleanup(); }
};
void ensureNetworkRuntime() { static NetworkRuntime runtime; (void)runtime; }
void closeNative(NativeSocket socket) noexcept { if (socket != InvalidSocket) closesocket(socket); }
std::string lastError(const char* operation) {
    return std::string(operation) + " failed, WSA error: " + std::to_string(WSAGetLastError());
}
#else
using NativeSocket = int;
constexpr NativeSocket InvalidSocket = -1;
void ensureNetworkRuntime() {}
void closeNative(NativeSocket socket) noexcept { if (socket != InvalidSocket) ::close(socket); }
std::string lastError(const char* operation) {
    return std::string(operation) + " failed, errno: " + std::to_string(errno);
}
#endif
}

struct TcpSocket::Impl {
    NativeSocket handle = InvalidSocket;
    explicit Impl(NativeSocket value) : handle(value) {}
    ~Impl() { closeNative(handle); }
};

TcpSocket::TcpSocket() {
    ensureNetworkRuntime();
    NativeSocket handle = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (handle == InvalidSocket) throw std::runtime_error(lastError("socket"));
    impl_ = std::make_unique<Impl>(handle);
}

TcpSocket::TcpSocket(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
TcpSocket::~TcpSocket() = default;
TcpSocket::TcpSocket(TcpSocket&& other) noexcept = default;
TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept = default;

void TcpSocket::connectTo(const std::string& address, unsigned short port) {
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    endpoint.sin_port = htons(port);
    if (inet_pton(AF_INET, address.c_str(), &endpoint.sin_addr) != 1)
        throw std::invalid_argument("Invalid IPv4 address: " + address);
    if (::connect(impl_->handle, reinterpret_cast<sockaddr*>(&endpoint), sizeof(endpoint)) < 0)
        throw std::runtime_error(lastError("connect"));
}

void TcpSocket::listenOn(unsigned short port, int backlog) {
    int reuse = 1;
#ifdef _WIN32
    setsockopt(impl_->handle, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#else
    setsockopt(impl_->handle, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    endpoint.sin_addr.s_addr = htonl(INADDR_ANY);
    endpoint.sin_port = htons(port);
    if (::bind(impl_->handle, reinterpret_cast<sockaddr*>(&endpoint), sizeof(endpoint)) < 0)
        throw std::runtime_error(lastError("bind"));
    if (::listen(impl_->handle, backlog) < 0)
        throw std::runtime_error(lastError("listen"));
}

TcpSocket TcpSocket::acceptSocket() {
    sockaddr_in clientAddress{};
#ifdef _WIN32
    int length = sizeof(clientAddress);
#else
    socklen_t length = sizeof(clientAddress);
#endif
    NativeSocket accepted = ::accept(impl_->handle, reinterpret_cast<sockaddr*>(&clientAddress), &length);
    if (accepted == InvalidSocket) throw std::runtime_error(lastError("accept"));
    return TcpSocket(std::make_unique<Impl>(accepted));
}

void TcpSocket::send(const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
#ifdef _WIN32
        int count = ::send(impl_->handle, data.data() + sent,
                           static_cast<int>(std::min<std::size_t>(data.size() - sent, 1'000'000)), 0);
#else
        ssize_t count = ::send(impl_->handle, data.data() + sent, data.size() - sent, 0);
#endif
        if (count <= 0) throw std::runtime_error(lastError("send"));
        sent += static_cast<std::size_t>(count);
    }
}

std::string TcpSocket::receive(std::size_t maxBytes) {
    if (maxBytes == 0) return {};
    std::string buffer(maxBytes, '\0');
#ifdef _WIN32
    int count = ::recv(impl_->handle, buffer.data(), static_cast<int>(std::min<std::size_t>(maxBytes, 1'000'000)), 0);
#else
    ssize_t count = ::recv(impl_->handle, buffer.data(), maxBytes, 0);
#endif
    if (count < 0) throw std::runtime_error(lastError("recv"));
    buffer.resize(static_cast<std::size_t>(count));
    return buffer;
}

void TcpSocket::close() noexcept { impl_.reset(); }
