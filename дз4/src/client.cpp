#include "protocol.hpp"
#include <iostream>
#include <limits>

int main(int argc, char* argv[]) {
    const std::string host = argc > 1 ? argv[1] : "127.0.0.1";
    const int port = argc > 2 ? std::stoi(argv[2]) : 54000;

    try {
        Request request;

        std::cout << "=== Создание заявки в техподдержку ===\n";
        std::cout << "Имя заявителя: ";
        std::getline(std::cin, request.applicant);

        std::cout << "Описание проблемы: ";
        std::getline(std::cin, request.description);

        std::cout << "Приоритет (1 - низкий, 2 - средний, 3 - высокий): ";
        int priority = 0;
        if (!(std::cin >> priority) || priority < 1 || priority > 3) {
            std::cerr << "Ошибка: выберите приоритет от 1 до 3.\n";
            return 1;
        }
        request.priority = static_cast<std::uint8_t>(priority);

        std::cout << "Предполагаемое время решения (часы): ";
        if (!(std::cin >> request.hours) || !std::isfinite(request.hours) || request.hours <= 0) {
            std::cerr << "Ошибка: введите положительное число.\n";
            return 1;
        }

        const auto packet = serialize(request);
        SocketRuntime runtime;
        Socket socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (socket == INVALID_SOCKET_VALUE) {
            std::cerr << "Не удалось создать сокет.\n";
            return 1;
        }

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<unsigned short>(port));
        if (inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
            closeSocket(socket);
            std::cerr << "Некорректный IPv4-адрес сервера.\n";
            return 1;
        }

        if (::connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
            closeSocket(socket);
            std::cerr << "Не удалось подключиться к серверу " << host << ":" << port << ".\n";
            return 1;
        }

        const bool sent = sendAll(socket, packet.data(), packet.size());
        closeSocket(socket);

        if (!sent) {
            std::cerr << "Ошибка отправки заявки.\n";
            return 1;
        }

        std::cout << "\nЗаявка успешно отправлена на сервер.\n";
    } catch (const std::exception& e) {
        std::cerr << "Ошибка: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
