#pragma once

#include <vector>
#include <optional>
#include <string>

namespace model {

// Артефакт: мир происхождения, слот, редкость (может отсутствовать),
// группа (только у псевдонор-артефактов) и миры доступности (world_artifact).
struct Artifact {
    int id = 0;
    int sourceWorldId = 0;
    std::string name;
    int slotId = 0;
    std::optional<int> rarityId;
    std::optional<int> groupId;
    std::string description;
    std::vector<int> worldIds;  // в каких мирах артефакт доступен
};

}  // namespace model