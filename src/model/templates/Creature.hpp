#pragma once

#include <vector>
#include <string>

namespace model {

// Существо мира: уровень, текстовый дроп, фракции обитания (creature_habitation).
struct Creature {
    int id = 0;
    int worldId = 0;
    std::string name;
    int level = 0;
    std::string dropText;
    std::string description;
    std::vector<int> fractionIds;  // где встречается (пусто = «нейтрал»)
};

}  // namespace model