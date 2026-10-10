#pragma once

#include <vector>
#include <string>

namespace model {

// Заклинание: тип школы, уровень, присущие стихии (spell_element).
struct Spell {
    int id = 0;
    int worldId = 0;
    std::string name;
    int spellTypeId = 0;
    int level = 0;
    std::string description;
    std::vector<int> elementIds;
};

}  // namespace model