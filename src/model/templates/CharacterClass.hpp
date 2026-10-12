#pragma once

#include <string>

namespace model {

// Класс персонажа (Воин/Маг/Технарь/Плут).
struct CharacterClass {
    int id = 0;
    std::string name;
};

}  // namespace model