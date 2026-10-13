#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace utils {

// Обрезка пробельных символов (пробел, \t, \n, \r, \f, \v) по обоим краям,
// изменяет строку на месте; строка из пробелов становится пустой.
void trim(std::string& str);

// Разбиение по разделителю (может быть многосимвольным, например " + ");
// пустые поля сохраняются — их отфильтровывает вызывающий код.
std::vector<std::string> split(const std::string& str, const std::string& delim);

// Все цифры строки подряд (внецифровые символы отбрасываются):
// "1200-900" -> "1200900", "10 рр" -> "10".
std::string extract_number(const std::string& str);

// Проверяет, что строка — это ровно `parts` чисел (только цифры), разделённых
// дефисами, например "1200-900-700-500" с parts=4. Пустая строка — false.
bool is_number_range(const std::string& str, size_t parts);

}