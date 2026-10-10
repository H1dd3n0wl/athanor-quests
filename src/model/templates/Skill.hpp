#pragma once

#include <vector>
#include <optional>
#include <string>

namespace model {

// Навык: класс (может отсутствовать), тип, цена (если платная),
// требования в виде DAG других навыков (skill_requirement) и
// произвольные текстовые требования (custom_skill_requirement).
struct Skill {
    int id = 0;
    int worldId = 0;
    std::string name;
    std::optional<int> classId;
    int typeId = 0;
    std::optional<int> cost;
    std::string description;
    std::vector<int> requiredSkillIds;     // DAG навыков-предпосылок
    std::vector<std::string> customRequirements;
};

}  // namespace model