#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace utils {

void trim(std::string& str);

std::vector<std::string> split(const std::string& str, const std::string& delim);

std::string extract_number(const std::string& str);

// Проверяет, что строка — это ровно `parts` чисел (только цифры), разделённых
// дефисами, например "1200-900-700-500" с parts=4. Пустая строка — false.
bool is_number_range(const std::string& str, size_t parts);

}