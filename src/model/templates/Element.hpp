#pragma once

#include <string>

namespace model {

// Справочник стихий (Воздух/Вода/Земля/Огонь).
struct Element {
    int id = 0;
    std::string name;
};

}  // namespace model