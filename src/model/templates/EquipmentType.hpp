#pragma once

#include <string>

namespace model {

// Тип экипировки (Helmet/Chest/Legs/Boots/Weapon/Shield/Other).
struct EquipmentType {
    int id = 0;
    std::string name;
};

}  // namespace model