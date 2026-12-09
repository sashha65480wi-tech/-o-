#include "protocol.hpp"
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

static std::string currentTime() {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    std::ostringstream out;
    out << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    return out.str();
}

static void printRequest(const Request& r, std::ostream& out) {
    out << "Дата и время: " << currentTime() << '\n'
        << "Заявитель: " << r.applicant << '\n'
        << "Описание: " << r.description << '\n'
        << "Приоритет: " << priorityName(r.priority) << '\n'
        << "Время решения: " << r.hours << " ч.\n"
        << "----------------------------------------\n";
}

int main(int argc, char* argv[]) {
    const int port = argc > 1 ? std::stoi(argv[1]) : 54000;

    try {
        SocketRuntime runtime;
        Socket server = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (server == INVALID_SOCKET_VALUE) {
            std::cerr << "Не удалось создать серверный сокет.\n";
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
        address.sin_addr.s_addr = htonl(INADDR_ANY);
        address.sin_port = htons(static_cast<unsigned short>(port));

        if (::bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
            closeSocket(server);
            std::cerr << "Не удалось привязать порт " << port << ".\n";
            return 1;
        }
        if (::listen(server, 10) < 0) {
            closeSocket(server);
            std::cerr << "Не удалось запустить прослушивание порта.\n";
            return 1;
        }

        std::cout << "Сервер техподдержки запущен. Порт: " << port << '\n'
                  << "Ожидание заявок... (Ctrl+C для остановки)\n";

        while (true) {
            sockaddr_in clientAddress{};
#ifdef _WIN32
            int clientLength = sizeof(clientAddress);
#else
            socklen_t clientLength = sizeof(clientAddress);
#endif
            Socket client = accept(server, reinterpret_cast<sockaddr*>(&clientAddress), &clientLength);
            if (client == INVALID_SOCKET_VALUE) {
                std::cerr << "Ошибка принятия подключения.\n";
                continue;
            }

            Request request;
            std::string error;
            if (receiveRequest(client, request, error)) {
                std::cout << "\n=== Получена новая заявка ===\n";
                printRequest(request, std::cout);

                std::ofstream log("requests.log", std::ios::app);
                if (log) {
                    log << "=== Заявка ===\n";
                    printRequest(request, log);
                    std::cout << "Заявка записана в requests.log\n";
                } else {
                    std::cerr << "Не удалось открыть requests.log для записи.\n";
                }
            } else {
                std::cerr << "Ошибка получения заявки: " << error << '\n';
            }
            closeSocket(client);
        }

        closeSocket(server);
    } catch (const std::exception& e) {
        std::cerr << "Критическая ошибка: " << e.what() << '\n';
        return 1;
    }
}
