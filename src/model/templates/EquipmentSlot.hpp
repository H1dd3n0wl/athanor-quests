#pragma once

#include <string>

namespace model {

// Слот экипировки (шлем/нагрудник/поножи/ботинки/оружие/щит).
struct EquipmentSlot {
    int id = 0;
    std::string name;
};

}  // namespace model