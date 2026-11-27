#pragma once

#include <winsock2.h>
#include <cstdint>
#include <limits>
#include "matrix.h"
#include "text_converter.h"

#ifdef _MSC_VER
#pragma comment(lib, "Ws2_32.lib")
#endif

namespace exchange
{
// Диалог в двух терминалах на одном компьютере.
constexpr unsigned short port = 27015;

struct Connection
{
    SOCKET socketHandle = INVALID_SOCKET;
    Connection() = default;
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    ~Connection()
    {
        if (socketHandle != INVALID_SOCKET)
        {
            closesocket(socketHandle);
        }
    }
};

inline bool openConnection(Connection& peer, bool server)
{
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);
    Connection listener;
    SOCKET& endpoint = server ? listener.socketHandle : peer.socketHandle;
    endpoint = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (endpoint == INVALID_SOCKET)
    {
        return false;
    }
    const auto* target = reinterpret_cast<const sockaddr*>(&address);
    if (!server)
    {
        return connect(endpoint, target, sizeof(address)) == 0;
    }
    if (bind(endpoint, target, sizeof(address)) != 0 || listen(endpoint, 1) != 0)
    {
        return false;
    }
    std::cout << "Боб ожидает Алису на 127.0.0.1:" << port << std::endl;
    peer.socketHandle = accept(endpoint, nullptr, nullptr);
    return peer.socketHandle != INVALID_SOCKET;
}

// TCP может передать только часть буфера за один вызов.
inline bool transfer(SOCKET peer, char* data, int length, bool sending)
{
    while (length > 0)
    {
        int count = sending ? send(peer, data, length, 0) : recv(peer, data, length, 0);
        if (count <= 0)
        {
            return false;
        }
        data += count;
        length -= count;
    }
    return true;
}

// Каждое число занимает 8 байт, первым идёт старший байт.
inline void pack(std::uint64_t value, unsigned char* bytes)
{
    for (int i = 7; i >= 0; --i)
    {
        bytes[i] = static_cast<unsigned char>(value);
        value >>= 8;
    }
}

inline std::uint64_t unpack(const unsigned char* bytes)
{
    std::uint64_t value = 0;
    for (int i = 0; i < 8; ++i)
    {
        value = (value << 8) | bytes[i];
    }
    return value;
}

inline bool transferMatrix(SOCKET peer, Matrix& matrix, bool sending)
{
    unsigned char buffer[2048];
    const size_t n = matrix.rows();
    const size_t total = n * n;
    for (size_t start = 0; start < total;)
    {
        const size_t count = (std::min)(sizeof(buffer) / 8, total - start);
        if (sending)
        {
            for (size_t i = 0; i < count; ++i)
            {
                pack(matrix((start + i) / n, (start + i) % n), buffer + 8 * i);
            }
        }
        if (!transfer(peer, reinterpret_cast<char*>(buffer), static_cast<int>(count * 8), sending))
        {
            return false;
        }
        if (!sending)
        {
            for (size_t i = 0; i < count; ++i)
            {
                const auto value = unpack(buffer + 8 * i);
                if (value >= static_cast<std::uint64_t>(matrix.modulus()))
                {
                    return false;
                }
                matrix((start + i) / n, (start + i) % n) = static_cast<long long>(value);
            }
        }
        start += count;
    }
    return true;
}

inline bool sendMessage(SOCKET peer, size_t n, long long modulus, const std::vector<long long>& cells,
                  size_t width, std::mt19937_64& rng)
{
    unsigned char header[32];
    pack(n, header);
    pack(modulus, header + 8);
    pack(cells.size(), header + 16);
    pack(width, header + 24);
    if (!transfer(peer, reinterpret_cast<char*>(header), sizeof(header), true))
    {
        return false;
    }
    Matrix B = Matrix::randomInvertible(n, modulus, rng);
    Matrix inverse = B.inverse();
    for (size_t start = 0; start < cells.size();)
    {
        Matrix A(n, n, modulus);
        const size_t count = (std::min)(n * n, cells.size() - start);
        for (size_t i = 0; i < count; ++i)
        {
            A(i / n, i % n) = cells[start + i];
        }
        Matrix X1 = B * A;
        Matrix X2(n, n, modulus);
        if (!transferMatrix(peer, X1, true) || !transferMatrix(peer, X2, false))
        {
            return false;
        }
        Matrix X3 = inverse * X2;
        if (!transferMatrix(peer, X3, true))
        {
            return false;
        }
        std::cout << "Блок " << start / (n * n) + 1 << ": выполнена третья передача.\n";
        start += count;
    }
    char receipt = 0;
    if (!transfer(peer, &receipt, 1, false) || receipt != 1)
    {
        return false;
    }
    std::cout << "Собеседник подтвердил получение сообщения.\n";
    return true;
}

inline bool receiveMessage(SOCKET peer, size_t& n, long long& modulus,
                           const char* sender, std::mt19937_64& rng)
{
    unsigned char header[32];
    if (!transfer(peer, reinterpret_cast<char*>(header), sizeof(header), false))
    {
        return false;
    }
    const auto dimension = unpack(header);
    const auto mod = unpack(header + 8);
    const auto length = unpack(header + 16);
    const auto width = unpack(header + 24);
    const auto maxCells = std::vector<long long>().max_size();
    if (dimension == 0 || dimension > maxCells / dimension || mod < 2 ||
        mod > static_cast<std::uint64_t>((std::numeric_limits<long long>::max)()) ||
        length > maxCells || width == 0 || width > std::numeric_limits<size_t>::digits ||
        length % width != 0)
    {
        std::cerr << "Некорректные параметры сообщения.\n";
        return false;
    }
    n = static_cast<size_t>(dimension);
    modulus = static_cast<long long>(mod);
    std::cout << "Получены параметры: " << n << "×" << n << ", модуль " << modulus << ".\n";
    Matrix C = Matrix::randomInvertible(n, modulus, rng);
    Matrix inverse = C.inverse();
    std::vector<long long> recovered;
    while (recovered.size() < length)
    {
        Matrix X1(n, n, modulus);
        if (!transferMatrix(peer, X1, false))
        {
            return false;
        }
        Matrix X2 = X1 * C;
        Matrix X3(n, n, modulus);
        if (!transferMatrix(peer, X2, true) || !transferMatrix(peer, X3, false))
        {
            return false;
        }
        Matrix A = X3 * inverse;
        const size_t count = (std::min)(n * n, static_cast<size_t>(length) - recovered.size());
        for (size_t i = 0; i < count; ++i)
        {
            recovered.push_back(A(i / n, i % n));
        }
    }
    const std::string text = decodeText(recovered, modulus, static_cast<size_t>(width));
    if (text.empty() && length != 0)
    {
        std::cerr << "Ошибка декодирования сообщения.\n";
        return false;
    }
    std::cout << sender << ": " << text << std::endl;
    char receipt = 1;
    return transfer(peer, &receipt, 1, true);
}

}
