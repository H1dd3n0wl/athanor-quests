#pragma once

#include <string>

namespace model {

// Справочник редкости (Обычная/Редкая/Эпическая/Легендарная).
struct Rarity {
    int id = 0;
    std::string name;
};

}  // namespace model