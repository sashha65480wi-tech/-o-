#pragma once

#include "net.hpp"
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>

struct Request {
    std::string applicant;
    std::string description;
    std::uint8_t priority = 1; // 1 - низкий, 2 - средний, 3 - высокий
    double hours = 1.0;
};

constexpr std::uint32_t MAX_NAME_SIZE = 200;
constexpr std::uint32_t MAX_DESCRIPTION_SIZE = 4000;

inline void appendU32(std::vector<char>& out, std::uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8)
        out.push_back(static_cast<char>((value >> shift) & 0xFF));
}

inline void appendU64(std::vector<char>& out, std::uint64_t value) {
    for (int shift = 56; shift >= 0; shift -= 8)
        out.push_back(static_cast<char>((value >> shift) & 0xFF));
}

inline std::uint32_t readU32(const char* p) {
    const auto* b = reinterpret_cast<const unsigned char*>(p);
    return (std::uint32_t(b[0]) << 24) | (std::uint32_t(b[1]) << 16) |
           (std::uint32_t(b[2]) << 8) | std::uint32_t(b[3]);
}

inline std::uint64_t readU64(const char* p) {
    const auto* b = reinterpret_cast<const unsigned char*>(p);
    std::uint64_t value = 0;
    for (int i = 0; i < 8; ++i) value = (value << 8) | b[i];
    return value;
}

// Формат: TREQ | версия | приоритет | длина имени | длина описания | часы | строки.
inline std::vector<char> serialize(const Request& request) {
    if (request.applicant.empty() || request.applicant.size() > MAX_NAME_SIZE)
        throw std::runtime_error("Имя должно содержать от 1 до 200 байт UTF-8");
    if (request.description.empty() || request.description.size() > MAX_DESCRIPTION_SIZE)
        throw std::runtime_error("Описание должно содержать от 1 до 4000 байт UTF-8");
    if (request.priority < 1 || request.priority > 3)
        throw std::runtime_error("Некорректный приоритет");
    if (!std::isfinite(request.hours) || request.hours <= 0.0)
        throw std::runtime_error("Время решения должно быть положительным числом");

    std::vector<char> out{'T', 'R', 'E', 'Q', 1,
                          static_cast<char>(request.priority)};
    appendU32(out, static_cast<std::uint32_t>(request.applicant.size()));
    appendU32(out, static_cast<std::uint32_t>(request.description.size()));

    static_assert(sizeof(double) == sizeof(std::uint64_t), "Требуется 64-битный double");
    std::uint64_t bits = 0;
    std::memcpy(&bits, &request.hours, sizeof(bits));
    appendU64(out, bits);

    out.insert(out.end(), request.applicant.begin(), request.applicant.end());
    out.insert(out.end(), request.description.begin(), request.description.end());
    return out;
}

inline bool receiveRequest(Socket socket, Request& request, std::string& error) {
    char header[22]{};
    if (!recvAll(socket, header, sizeof(header))) {
        error = "Не удалось получить заголовок заявки";
        return false;
    }

    if (std::memcmp(header, "TREQ", 4) != 0 || header[4] != 1) {
        error = "Неверная сигнатура или версия протокола";
        return false;
    }

    const auto priority = static_cast<std::uint8_t>(header[5]);
    const std::uint32_t nameSize = readU32(header + 6);
    const std::uint32_t descriptionSize = readU32(header + 10);
    const std::uint64_t bits = readU64(header + 14);

    if (priority < 1 || priority > 3 ||
        nameSize == 0 || nameSize > MAX_NAME_SIZE ||
        descriptionSize == 0 || descriptionSize > MAX_DESCRIPTION_SIZE) {
        error = "Некорректные поля заявки";
        return false;
    }

    request.applicant.resize(nameSize);
    request.description.resize(descriptionSize);
    if (!recvAll(socket, request.applicant.data(), nameSize) ||
        !recvAll(socket, request.description.data(), descriptionSize)) {
        error = "Соединение прервано при получении данных";
        return false;
    }

    std::memcpy(&request.hours, &bits, sizeof(bits));
    if (!std::isfinite(request.hours) || request.hours <= 0.0) {
        error = "Некорректное время решения";
        return false;
    }
    request.priority = priority;
    return true;
}

inline const char* priorityName(std::uint8_t priority) {
    switch (priority) {
        case 1: return "Низкий";
        case 2: return "Средний";
        case 3: return "Высокий";
        default: return "Неизвестный";
    }
}
