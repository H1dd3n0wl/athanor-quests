#pragma once

#include <string>

namespace model {

// Драгоценный камень для будущей инкрустации.
struct Gem {
    int id = 0;
    std::string name;
    int rarityId = 0;
    std::string description;
};

}  // namespace model