#include "network.hpp"

#include <iostream>
#include <algorithm>
#include <cctype>

namespace {
constexpr unsigned short DEFAULT_PORT = 54000;

std::string normalize_choice(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::toupper(c)); });

    if (value == "1" || value == "R" || value == "ROCK" || value == "КАМЕНЬ") return "ROCK";
    if (value == "2" || value == "S" || value == "SCISSORS" || value == "НОЖНИЦЫ") return "SCISSORS";
    if (value == "3" || value == "P" || value == "PAPER" || value == "БУМАГА") return "PAPER";
    return "";
}

std::string display_choice(const std::string& choice) {
    if (choice == "ROCK") return "Камень";
    if (choice == "SCISSORS") return "Ножницы";
    return "Бумага";
}
}

int main(int argc, char* argv[]) {
    try {
        SocketRuntime runtime;
        std::string host = "127.0.0.1";
        unsigned short port = DEFAULT_PORT;

        if (argc >= 2) host = argv[1];
        if (argc >= 3) {
            int parsed = std::stoi(argv[2]);
            if (parsed < 1 || parsed > 65535) {
                std::cerr << "Порт должен быть в диапазоне 1–65535.\n";
                return 1;
            }
            port = static_cast<unsigned short>(parsed);
        }

        std::cout << "=== Клиент «Камень-ножницы-бумага» ===\n";
        std::cout << "Подключение к серверу " << host << ":" << port << "...\n";

        socket_t server = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (server == INVALID_SOCKET_VALUE)
            throw std::runtime_error("Не удалось создать сокет: " + socket_error());

        sockaddr_in server_address{};
        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(port);

        if (inet_pton(AF_INET, host.c_str(), &server_address.sin_addr) <= 0) {
            close_socket(server);
            throw std::runtime_error("Некорректный IPv4-адрес сервера.");
        }

        if (::connect(server, reinterpret_cast<sockaddr*>(&server_address),
                      sizeof(server_address)) < 0) {
            std::string error = socket_error();
            close_socket(server);
            throw std::runtime_error("Не удалось подключиться к серверу: " + error);
        }

        std::cout << "Подключение установлено!\n\n";
        std::cout << "Выберите жест:\n";
        std::cout << "1 — Камень\n2 — Ножницы\n3 — Бумага\n";
        std::cout << "Ваш выбор: ";

        std::string input;
        std::getline(std::cin, input);
        const std::string choice = normalize_choice(input);

        if (choice.empty()) {
            close_socket(server);
            std::cerr << "Неверный выбор. Запустите клиента ещё раз и введите 1, 2 или 3.\n";
            return 1;
        }

        if (!send_line(server, choice)) {
            close_socket(server);
            throw std::runtime_error("Не удалось отправить выбор на сервер.");
        }

        std::cout << "\nВы выбрали: " << display_choice(choice) << "\n";
        std::cout << "Ожидание результата второго игрока...\n";

        std::string result;
        if (!receive_line(server, result)) {
            close_socket(server);
            throw std::runtime_error("Соединение с сервером прервано до получения результата.");
        }

        std::cout << "\n=== Результат игры ===\n";
        if (result == "WIN") std::cout << "Поздравляем! Вы победили!\n";
        else if (result == "LOSE") std::cout << "Вы проиграли. Повезёт в следующий раз!\n";
        else if (result == "DRAW") std::cout << "Ничья! У вас одинаковые жесты.\n";
        else if (result == "ERROR") std::cout << "Раунд отменён: сервер получил некорректные данные.\n";
        else std::cout << "Сервер вернул неизвестный ответ: " << result << "\n";

        close_socket(server);
        return 0;
    }
    catch (const std::exception& ex) {
        std::cerr << "Ошибка: " << ex.what() << "\n";
        return 1;
    }
}
