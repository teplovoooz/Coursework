#pragma once

#include <iostream>
#include <string>
#include <vector>

// Номер символа в таблице служит его кодом. Точка имеет код 0.
inline const std::vector<std::string> alphabet =
{
    ".", "а", "б", "в", "г", "д", "е", "ё", "ж", "з", "и", "й", "к", "л", "м", "н", "о",
    "п", "р", "с", "т", "у", "ф", "х", "ц", "ч", "ш", "щ", "ъ", "ы", "ь", "э", "ю", "я", " ",
    "А", "Б", "В", "Г", "Д", "Е", "Ё", "Ж", "З", "И", "Й", "К", "Л", "М", "Н", "О",
    "П", "Р", "С", "Т", "У", "Ф", "Х", "Ц", "Ч", "Ш", "Щ", "Ъ", "Ы", "Ь", "Э", "Ю", "Я",
    "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m",
    "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z",
    "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", ",", "!", "?", "-", ":", ";"
};

inline bool encodeText(const std::string& text, long long modulus,
                       std::vector<long long>& cells, size_t& digitsPerSymbol)
{
    if (modulus < 2)
    {
        std::cerr << "Для текста нужен модуль не меньше 2.\n";
        return false;
    }
    std::vector<size_t> codes;
    size_t position = 0;
    size_t largestCode = 0;
    while (position < text.size())
    {
        size_t code = 0;
        while (code < alphabet.size() &&
               text.compare(position, alphabet[code].size(), alphabet[code]) != 0)
        {
            ++code;
        }
        if (code == alphabet.size())
        {
            std::cerr << "Символ в позиции " << codes.size() + 1 << " отсутствует в алфавите.\n";
            return false;
        }
        codes.push_back(code);
        if (code > largestCode)
        {
            largestCode = code;
        }
        position += alphabet[code].size();
    }

    digitsPerSymbol = 1;
    for (long long value = static_cast<long long>(largestCode); value >= modulus; value /= modulus)
    {
        ++digitsPerSymbol;
    }
    cells.clear();
    for (long long code : codes)
    {
        size_t start = cells.size();
        cells.resize(start + digitsPerSymbol);
        for (size_t digit = digitsPerSymbol; digit > 0; --digit)
        {
            cells[start + digit - 1] = code % modulus;
            code /= modulus;
        }
    }
    return true;
}

inline std::string decodeText(const std::vector<long long>& cells, long long modulus,
                              size_t digitsPerSymbol)
{
    std::string text;
    if (modulus < 2 || digitsPerSymbol == 0 || cells.size() % digitsPerSymbol != 0)
    {
        return text;
    }
    const long long lastCode = static_cast<long long>(alphabet.size()) - 1;
    for (size_t start = 0; start < cells.size(); start += digitsPerSymbol)
    {
        long long code = 0;
        for (size_t digit = 0; digit < digitsPerSymbol; ++digit)
        {
            const long long value = cells[start + digit];
            if (value < 0 || value >= modulus || value > lastCode || code > (lastCode - value) / modulus)
            {
                return {};
            }
            code = code * modulus + value;
        }
        text += alphabet[code];
    }
    return text;
}
