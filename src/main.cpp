#include <iostream>
#include <sstream>
#include <string>
#ifdef _WIN32
#define NOMINMAX
#include "../include/matrix_exchange.h"
#include <windows.h>
#endif
#include "../include/matrix.h"
#include "text_converter.h"

bool readMessage(std::string& message)
{
    message.clear();
#ifdef _WIN32
    // Читаем клавиатуру в Unicode, чтобы Windows передала русские буквы целиком.
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode;
    if (GetConsoleMode(input, &mode))
    {
        std::wstring line;
        wchar_t buffer[256];
        while (line.empty() || line.back() != L'\n')
        {
            DWORD count;
            if (!ReadConsoleW(input, buffer, 256, &count, nullptr) || count == 0)
            {
                return false;
            }
            line.append(buffer, count);
        }
        line.pop_back();
        if (!line.empty() && line.back() == L'\r')
        {
            line.pop_back();
        }
        if (line.empty())
        {
            return true;
        }
        int bytes = WideCharToMultiByte(CP_UTF8, 0, line.c_str(), -1, nullptr, 0, nullptr, nullptr);
        if (bytes == 0)
        {
            return false;
        }
        message.resize(bytes);
        if (!WideCharToMultiByte(CP_UTF8, 0, line.c_str(), -1, message.data(), bytes, nullptr, nullptr))
        {
            return false;
        }
        message.pop_back();
        return true;
    }
#endif
    return static_cast<bool>(std::getline(std::cin, message));
}

#ifdef _WIN32
namespace exchange
{
bool chat(SOCKET peer, bool server, size_t n, long long modulus,
          const std::vector<long long>& firstMessage, size_t width)
{
    std::mt19937_64 rng(std::random_device{}());
    const char* sender = server ? "Алиса" : "Боб";
    if (!server && !sendMessage(peer, n, modulus, firstMessage, width, rng))
    {
        return false;
    }

    bool firstTurn = server;
    while (true)
    {
        char hasReply = 0;
        if (!firstTurn)
        {
            std::cout << "Ожидание ответа..." << std::endl;
            if (!transfer(peer, &hasReply, 1, false))
            {
                return false;
            }
            if (hasReply == 0)
            {
                std::cout << "Диалог завершён.\n";
                return true;
            }
            if (hasReply != 1)
            {
                return false;
            }
        }
        firstTurn = false;
        if (!receiveMessage(peer, n, modulus, sender, rng))
        {
            return false;
        }

        std::string choice;
        do
        {
            std::cout << "Продолжить диалог? (+ продолжить, - завершить): " << std::flush;
            if (!readMessage(choice) || choice == "-")
            {
                char end = 0;
                if (!transfer(peer, &end, 1, true))
                {
                    return false;
                }
                std::cout << "Диалог завершён.\n";
                return true;
            }
        }
        while (choice != "+");

        std::vector<long long> cells;
        std::string reply;
        do
        {
            std::cout << "Ваш ответ: " << std::flush;
            if (!readMessage(reply))
            {
                char end = 0;
                return transfer(peer, &end, 1, true);
            }
        }
        while (!encodeText(reply, modulus, cells, width));

        hasReply = 1;
        if (!transfer(peer, &hasReply, 1, true) ||
            !sendMessage(peer, n, modulus, cells, width, rng))
        {
            return false;
        }
    }
}

int run(bool server, size_t n = 0, long long modulus = 0,
               const std::vector<long long>& cells = {}, size_t width = 1)
{
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
    {
        std::cerr << "Не удалось запустить Winsock.\n";
        return 1;
    }
    bool success = false;
    {
        Connection peer;
        if (openConnection(peer, server))
        {
            success = chat(peer.socketHandle, server, n, modulus, cells, width);
            if (!success)
            {
                std::cerr << "Обмен прерван.\n";
            }
        }
        else
        {
            std::cerr << (server ? "Боб не смог открыть порт. " : "Не удалось подключиться. Сначала запустите Боба. ")
                      << "Код Winsock: " << WSAGetLastError() << '\n';
        }
    }
    WSACleanup();
    return success ? 0 : 1;
}
}
#endif

long long positiveInteger(const std::string& input)
{
    long long value = 0;
    std::istringstream number(input);
    char extra;
    if (!(number >> value) || value < 1 || (number >> extra))
    {
        std::cerr << "Введите целое положительное число.\n";
        return 0;
    }
    return value;
}

int main(int argc, char* argv[])
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    std::cout << "=== Пример использования Matrix ===\n\n";

    std::string input;
    bool networkAlice = false;
#ifdef _WIN32
    if (argc > 2)
    {
        std::cerr << "Допустимые режимы: alice, bob, demo.\n";
        return 1;
    }
    if (argc == 2)
    {
        input = argv[1];
    }
    else
    {
        std::cout << "Введите bob для приёма, alice для отправки или размер матрицы для примера: ";
        std::cin >> input;
    }
    if (input == "bob")
    {
        if (argc == 1)
        {
            std::getline(std::cin, input); // Заканчиваем строку с выбором роли.
        }
        return exchange::run(true);
    }
    networkAlice = input == "alice";
    if (networkAlice || input == "demo")
#endif
    {
        std::cout << "Введите размер квадратной матрицы N (для N×N): ";
        std::cin >> input;
    }
    const unsigned long long dimension = positiveInteger(input);
    if (dimension == 0)
    {
        return 1;
    }
    if (dimension > std::vector<Matrix::elem_t>().max_size() / dimension)
    {
        std::cerr << "Матрица такого размера не помещается в память.\n";
        return 1;
    }
    const size_t size = static_cast<size_t>(dimension);
    std::cout << "Введите модуль (любое целое положительное число): ";
    input.clear();
    std::cin >> input;
    const long long modulus = positiveInteger(input);
    if (modulus == 0)
    {
        return 1;
    }

    std::string message;
    std::getline(std::cin, message); // Заканчиваем строку с модулем.
    message.clear();
    std::cout << (networkAlice ? "Введите сообщение Алисы: " :
                  "Введите сообщение Алисы (Enter — пример со случайной матрицей): ") << std::flush;
    if (!readMessage(message))
    {
        std::cerr << "Не удалось прочитать сообщение.\n";
        return 1;
    }
    std::vector<long long> cells;
    size_t digitsPerSymbol = 1;
    if ((networkAlice || !message.empty()) && !encodeText(message, modulus, cells, digitsPerSymbol))
    {
        return 1;
    }

#ifdef _WIN32
    if (networkAlice)
    {
        return exchange::run(false, size, modulus, cells, digitsPerSymbol);
    }
#endif
    std::cout << "\nСоздание матриц " << size << "×" << size << " по модулю " << modulus << "\n";
    std::mt19937_64 rng(std::random_device{}());
    Matrix B = Matrix::randomInvertible(size, modulus, rng);
    Matrix C = Matrix::randomInvertible(size, modulus, rng);

    Matrix B_inv = B.inverse();
    Matrix C_inv = C.inverse();
    std::cout << "Ключ Алисы B =\n" << B << "Ключ Боба C =\n" << C;
    if (message.empty())
    {
        std::cout << "B⁻¹ =\n" << B_inv << "C⁻¹ =\n" << C_inv;
    }

    const size_t capacity = size * size;
    const size_t blocks = cells.empty() ? 1 : 1 + (cells.size() - 1) / capacity;
    std::vector<long long> recovered;
    for (size_t block = 0; block < blocks; ++block)
    {
        Matrix A(size, size, modulus);
        const size_t offset = block * capacity;
        const size_t used = (std::min)(capacity, cells.size() - offset);
        if (message.empty())
        {
            A = Matrix::random(size, size, modulus, rng);
        }
        // Незаполненные ячейки уже содержат код точки (0).
        for (size_t i = 0; i < used; ++i)
        {
            A(i / size, i % size) = cells[offset + i];
        }

        Matrix X1 = B * A;
        Matrix X2 = X1 * C;
        Matrix X3 = B_inv * X2;
        Matrix result = X3 * C_inv;

        std::cout << "\nБлок " << block + 1 << "\nA =\n" << A;
        std::cout << "X1 = B * A =\n" << X1;
        std::cout << "X2 = X1 * C =\n" << X2;
        std::cout << "X3 = B⁻¹ * X2 =\n" << X3;
        std::cout << "Результат = X3 * C⁻¹ =\n" << result;
        if (!(result == A))
        {
            std::cerr << "Ошибка восстановления блока.\n";
            return 1;
        }
        std::cout << "Результат == A? ДА\n";
        if (message.empty())
        {
            Matrix AE = A * Matrix::identity(size, modulus);
            std::cout << "A * E =\n" << AE;
            std::cout << "A * E == A? " << (AE == A ? "ДА" : "НЕТ") << "\n";
        }
        for (size_t i = 0; i < used; ++i)
        {
            recovered.push_back(result(i / size, i % size));
        }
    }
    if (!message.empty())
    {
        std::cout << "Сообщение Боба: " << decodeText(recovered, modulus, digitsPerSymbol) << '\n';
    }
    return 0;
}
