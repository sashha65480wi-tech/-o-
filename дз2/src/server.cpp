#include "network.hpp"

#include <iostream>
#include <array>
#include <cctype>
#include <algorithm>

namespace {
constexpr unsigned short DEFAULT_PORT = 54000;

std::string normalize_choice(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::toupper(c)); });

    if (value == "R" || value == "ROCK" || value == "КАМЕНЬ") return "ROCK";
    if (value == "P" || value == "PAPER" || value == "БУМАГА") return "PAPER";
    if (value == "S" || value == "SCISSORS" || value == "НОЖНИЦЫ") return "SCISSORS";
    return "";
}

std::string result_for(const std::string& first, const std::string& second) {
    if (first == second) return "DRAW";
    if ((first == "ROCK" && second == "SCISSORS") ||
        (first == "SCISSORS" && second == "PAPER") ||
        (first == "PAPER" && second == "ROCK")) {
        return "WIN";
    }
    return "LOSE";
}
}

int main(int argc, char* argv[]) {
    try {
        SocketRuntime runtime;
        unsigned short port = DEFAULT_PORT;

        if (argc >= 2) {
            int parsed = std::stoi(argv[1]);
            if (parsed < 1 || parsed > 65535) {
                std::cerr << "Порт должен быть в диапазоне 1–65535.\n";
                return 1;
            }
            port = static_cast<unsigned short>(parsed);
        }

        socket_t listener = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listener == INVALID_SOCKET_VALUE)
            throw std::runtime_error("Не удалось создать серверный сокет: " + socket_error());

        int reuse = 1;
#ifdef _WIN32
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#else
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_ANY);
        address.sin_port = htons(port);

        if (::bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
            std::string error = socket_error();
            close_socket(listener);
            throw std::runtime_error("Не удалось привязать порт: " + error);
        }

        if (::listen(listener, 2) < 0) {
            std::string error = socket_error();
            close_socket(listener);
            throw std::runtime_error("Не удалось запустить прослушивание: " + error);
        }

        std::cout << "=== Сервер «Камень-ножницы-бумага» ===\n";
        std::cout << "Сервер запущен. Порт: " << port << "\n";
        std::cout << "Ожидание подключения двух игроков...\n\n";

        std::array<socket_t, 2> players{INVALID_SOCKET_VALUE, INVALID_SOCKET_VALUE};

        for (int i = 0; i < 2; ++i) {
            sockaddr_in client_address{};
#ifdef _WIN32
            int address_length = sizeof(client_address);
#else
            socklen_t address_length = sizeof(client_address);
#endif
            players[i] = ::accept(listener,
                reinterpret_cast<sockaddr*>(&client_address), &address_length);

            if (players[i] == INVALID_SOCKET_VALUE) {
                std::string error = socket_error();
                for (auto s : players) close_socket(s);
                close_socket(listener);
                throw std::runtime_error("Ошибка подключения клиента: " + error);
            }

            char ip[INET_ADDRSTRLEN]{};
            inet_ntop(AF_INET, &client_address.sin_addr, ip, sizeof(ip));
            std::cout << "Игрок " << (i + 1) << " подключился: " << ip << "\n";
        }

        std::cout << "\nОба игрока подключены. Ожидание их выбора...\n";

        std::array<std::string, 2> choices;
        bool received = true;
        for (int i = 0; i < 2; ++i) {
            std::string raw;
            if (!receive_line(players[i], raw)) {
                std::cerr << "Не удалось получить выбор игрока " << (i + 1) << ".\n";
                received = false;
                break;
            }
            choices[i] = normalize_choice(raw);
            std::cout << "Игрок " << (i + 1) << " отправил выбор: " << raw << "\n";
        }

        if (!received || choices[0].empty() || choices[1].empty()) {
            for (auto player : players) {
                if (player != INVALID_SOCKET_VALUE)
                    send_line(player, "ERROR");
            }
            std::cerr << "Раунд отменён: получен некорректный выбор или соединение прервано.\n";
        } else {
            const std::string first_result = result_for(choices[0], choices[1]);
            const std::string second_result = result_for(choices[1], choices[0]);

            send_line(players[0], first_result);
            send_line(players[1], second_result);

            std::cout << "\n=== Результат раунда ===\n";
            std::cout << "Игрок 1: " << choices[0] << " — "
                      << (first_result == "WIN" ? "ПОБЕДА" :
                          first_result == "LOSE" ? "ПОРАЖЕНИЕ" : "НИЧЬЯ") << "\n";
            std::cout << "Игрок 2: " << choices[1] << " — "
                      << (second_result == "WIN" ? "ПОБЕДА" :
                          second_result == "LOSE" ? "ПОРАЖЕНИЕ" : "НИЧЬЯ") << "\n";
        }

        for (auto player : players) close_socket(player);
        close_socket(listener);
        std::cout << "\nСервер завершил работу.\n";
        return 0;
    }
    catch (const std::exception& ex) {
        std::cerr << "Ошибка: " << ex.what() << "\n";
        return 1;
    }
}
