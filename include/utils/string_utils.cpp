#include "string_utils.hpp"

void utils::trim(std::string& str) {
    const char* whitespace = " \t\n\r\f\v";
    size_t start = str.find_first_not_of(whitespace);
    size_t end = str.find_last_not_of(whitespace);

    // Erase trailing spaces first, then leading spaces
    if (end != std::string::npos) str.erase(end + 1);
    if (start != std::string::npos)
        str.erase(0, start);
    else
        str.clear();
}

std::vector<std::string> utils::split(const std::string& str,
                                      std::string delim) {

    std::vector<std::string> words;

    for (auto&& subrange : str | std::views::split(delim)) {
        words.emplace_back(subrange.begin(), subrange.end());
    }

    return words;
}

std::string utils::extract_number(const std::string& str) {
    std::string res;
    std::copy_if(str.begin(), str.end(), std::back_inserter(res),
                 [](char c) { return std::isdigit(c); });

    return res;
}

std::string utils::to_lower(std::string str) {
    std::string res = str;
    std::transform(str.begin(), str.end(), res.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return res;
}