#pragma once

#include <iostream>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>
#include <algorithm>

namespace utils {

void trim(std::string& str);

std::vector<std::string> split(const std::string& str, std::string delim);

std::string extract_number(const std::string& str);

std::string to_lower(std::string str);

}