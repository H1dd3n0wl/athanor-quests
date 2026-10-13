#include "string_utils.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <ranges>
#include <string>
#include <vector>

void utils::trim(std::string& str) {
    const char* whitespace = " \t\n\r\f\v";
    size_t start = str.find_first_not_of(whitespace);
    size_t end = str.find_last_not_of(whitespace);

    // Сначала удаляем хвост (позиция start от этого не меняется), затем
    // ведущие пробелы; строка из пробелов очищается целиком.
    if (end != std::string::npos) str.erase(end + 1);
    if (start != std::string::npos)
        str.erase(0, start);
    else
        str.clear();
}

std::vector<std::string> utils::split(const std::string& str,
                                      const std::string& delim) {

    std::vector<std::string> words;

    for (auto&& subrange : str | std::views::split(delim)) {
        words.emplace_back(subrange.begin(), subrange.end());
    }

    return words;
}

std::string utils::extract_number(const std::string& str) {
    std::string res;
    res.reserve(str.size());
    std::copy_if(str.begin(), str.end(), std::back_inserter(res),
                 [](unsigned char c) { return std::isdigit(c); });

    return res;
}

bool utils::is_number_range(const std::string& str, size_t parts) {
    if (str.empty() || parts == 0) {
        return false;
    }

    size_t current_parts = 1;
    bool expect_digit = true;
    for (const char c : str) {
        if (std::isdigit(static_cast<unsigned char>(c))) {
            expect_digit = false;  // внутри числа
        } else if (c == '-') {
            if (expect_digit) {
                return false;  // пустое число перед дефисом
            }
            ++current_parts;
            if (current_parts > parts) {
                return false;
            }
            expect_digit = true;  // начинаем следующее число
        } else {
            return false;  // не цифра и не дефис
        }
    }

    // Строка не должна заканчиваться дефисом, и частей должно быть ровно parts.
    return !expect_digit && current_parts == parts;
}