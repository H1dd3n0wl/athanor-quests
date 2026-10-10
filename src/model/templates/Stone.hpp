#pragma once

#include <string>

namespace model {

// Камень: редкость, описание (+ стихийная принадлежность в тексте).
struct Stone {
    int id = 0;
    std::string name;
    int rarityId = 0;
    std::string description;
};

}  // namespace model