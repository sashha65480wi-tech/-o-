#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
    #define NOMINMAX
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h>
    using socket_t = SOCKET;
    constexpr socket_t INVALID_SOCKET_VALUE = INVALID_SOCKET;
    void closeSocket(socket_t s) { closesocket(s); }
#else
    #include <arpa/inet.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <unistd.h>
    #include <limits.h>
    using socket_t = int;
    constexpr socket_t INVALID_SOCKET_VALUE = -1;
    void closeSocket(socket_t s) { close(s); }
#endif

namespace fs = std::filesystem;

fs::path executableDirectory() {
#ifdef _WIN32
    std::vector<char> buffer(32768);
    DWORD length = GetModuleFileNameA(nullptr, buffer.data(),
                                      static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size())
        throw std::runtime_error("Не удалось определить папку программы.");
    return fs::path(std::string(buffer.data(), length)).parent_path();
#else
    char buffer[PATH_MAX + 1] = {};
    const auto length = readlink("/proc/self/exe", buffer, PATH_MAX);
    if (length <= 0)
        throw std::runtime_error("Не удалось определить папку программы.");
    buffer[length] = '\\0';
    return fs::path(buffer).parent_path();
#endif
}

std::string decodeUrl(const std::string& value) {
    std::string result;
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };

    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%' && i + 2 < value.size()) {
            int high = hex(value[i + 1]);
            int low = hex(value[i + 2]);
            if (high < 0 || low < 0) return {};
            char decoded = static_cast<char>((high << 4) | low);
            if (decoded == '\\0') return {};
            result.push_back(decoded);
            i += 2;
        } else {
            result.push_back(value[i] == '+' ? ' ' : value[i]);
        }
    }
    return result;
}

std::string response(int status, const std::string& reason,
                     const std::string& body) {
    std::ostringstream out;
    out << "HTTP/1.1 " << status << ' ' << reason << "\r\n"
        << "Content-Type: text/plain; charset=utf-8\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Connection: close\r\n"
        << "X-Content-Type-Options: nosniff\r\n\r\n"
        << body;
    return out.str();
}

bool sendAll(socket_t client, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
#ifdef _WIN32
        int count = send(client, data.data() + sent,
                         static_cast<int>(data.size() - sent), 0);
#else
        ssize_t count = send(client, data.data() + sent, data.size() - sent, 0);
#endif
        if (count <= 0) return false;
        sent += static_cast<std::size_t>(count);
    }
    return true;
}

bool insideRoot(const fs::path& root, const fs::path& file) {
    auto r = root.begin();
    auto f = file.begin();
    for (; r != root.end(); ++r, ++f) {
        if (f == file.end() || *r != *f) return false;
    }
    return true;
}

void handleClient(socket_t client, const fs::path& root) {
    std::string request;
    char buffer[4096];

    while (request.find("\r\n\r\n") == std::string::npos &&
           request.size() < 16384) {
#ifdef _WIN32
        int count = recv(client, buffer, sizeof(buffer), 0);
#else
        ssize_t count = recv(client, buffer, sizeof(buffer), 0);
#endif
        if (count <= 0) break;
        request.append(buffer, static_cast<std::size_t>(count));
    }

    if (request.find("\r\n\r\n") == std::string::npos) {
        sendAll(client, response(400, "Bad Request",
                                 "Некорректный HTTP-запрос.\n"));
        return;
    }

    std::istringstream input(request);
    std::string method, target, version;
    input >> method >> target >> version;

    if (method != "GET") {
        sendAll(client, response(405, "Method Not Allowed",
                                 "Поддерживается только метод GET.\n"));
        return;
    }

    if (target.empty() || target.front() != '/') {
        sendAll(client, response(400, "Bad Request", "Некорректный адрес.\n"));
        return;
    }

    const auto query = target.find_first_of("?#");
    if (query != std::string::npos) target.erase(query);

    const std::string decoded = decodeUrl(target);
    if (decoded.empty() || decoded.front() != '/' ||
        decoded.find('\\\\') != std::string::npos) {
        sendAll(client, response(400, "Bad Request", "Некорректный путь.\n"));
        return;
    }

    if (decoded == "/") {
        sendAll(client, response(200, "OK",
            "HTTP-сервер работает.\n"
            "Откройте /homework/example.txt для просмотра примера.\n"));
        return;
    }

    const fs::path relative = fs::path(decoded.substr(1));
    std::string extension = relative.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    if (extension != ".txt" && extension != ".log") {
        sendAll(client, response(404, "Not Found",
                                 "Файл не найден. Разрешены .txt и .log.\n"));
        return;
    }

    try {
        const fs::path candidate = fs::weakly_canonical(root / relative);
        if (!insideRoot(root, candidate) ||
            !fs::exists(candidate) || !fs::is_regular_file(candidate)) {
            sendAll(client, response(404, "Not Found",
                                     "Заданный файл отсутствует на сервере.\n"));
            return;
        }

        std::ifstream file(candidate, std::ios::binary);
        if (!file) {
            sendAll(client, response(404, "Not Found",
                                     "Не удалось открыть заданный файл.\n"));
            return;
        }

        std::ostringstream contents;
        contents << file.rdbuf();
        sendAll(client, response(200, "OK", contents.str()));
    } catch (const fs::filesystem_error&) {
        sendAll(client, response(404, "Not Found",
                                 "Заданный файл отсутствует на сервере.\n"));
    }
}

int main() {
#ifdef _WIN32
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        std::cerr << "Ошибка инициализации Winsock.\n";
        return 1;
    }
#endif

    try {
        const fs::path root = fs::canonical(executableDirectory());
        socket_t server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (server == INVALID_SOCKET_VALUE) {
            std::cerr << "Не удалось создать сокет.\n";
#ifdef _WIN32
            WSACleanup();
#endif
            return 1;
        }

        int reuse = 1;
#ifdef _WIN32
        setsockopt(server, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#else
        setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(8080);
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

        if (bind(server, reinterpret_cast<sockaddr*>(&address),
                 sizeof(address)) < 0) {
            std::cerr << "Не удалось занять порт 8080. Возможно, он уже используется.\n";
            closeSocket(server);
#ifdef _WIN32
            WSACleanup();
#endif
            return 1;
        }

        if (listen(server, 10) < 0) {
            std::cerr << "Не удалось начать прослушивание порта.\n";
            closeSocket(server);
#ifdef _WIN32
            WSACleanup();
#endif
            return 1;
        }

        std::cout << "HTTP-сервер запущен: http://127.0.0.1:8080\n"
                  << "Корневая папка: " << root.string() << "\n"
                  << "Для остановки нажмите Ctrl+C.\n";

        while (true) {
            sockaddr_in clientAddress{};
#ifdef _WIN32
            int clientLength = sizeof(clientAddress);
#else
            socklen_t clientLength = sizeof(clientAddress);
#endif
            socket_t client = accept(server,
                reinterpret_cast<sockaddr*>(&clientAddress), &clientLength);
            if (client == INVALID_SOCKET_VALUE) continue;
            handleClient(client, root);
            closeSocket(client);
        }
    } catch (const std::exception& error) {
        std::cerr << "Ошибка: " << error.what() << '\n';
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
