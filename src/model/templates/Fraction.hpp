#pragma once

#include <string>

namespace model {

// Фракция мира: race, числовые показатели money/power/magic/tech/friendship/
// resources, place (регион), capital, description. В карточке бота money
// не выводится.
struct Fraction {
    int id = 0;
    int worldId = 0;
    std::string name;
    std::string race;
    int money = 0;
    int power = 0;
    int magic = 0;
    int tech = 0;
    int friendship = 0;
    int resources = 0;
    std::string place;
    std::string capital;
    std::string description;
};

}  // namespace model