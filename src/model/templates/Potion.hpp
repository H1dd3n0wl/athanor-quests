#pragma once

#include <string>

namespace model {

// Зелье: count — число зелий из скобок исходного названия («Зелье Силы (5)»
// -> 5), recipy — текст рецепта, description — эффект.
struct Potion {
    int id = 0;
    int worldId = 0;
    std::string name;
    int count = 0;
    std::string recipy;
    std::string description;
};

}  // namespace model