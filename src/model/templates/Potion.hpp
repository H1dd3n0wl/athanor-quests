#pragma once

#include <string>

namespace model {

// Зелье: количество на «рецепт», текстовый рецепт и эффект.
struct Potion {
    int id = 0;
    int worldId = 0;
    std::string name;
    int count = 0;
    std::string recipy;
    std::string description;
};

}  // namespace model