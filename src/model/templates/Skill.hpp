#pragma once

#include <vector>
#include <optional>
#include <string>

namespace model {

// Навык: класс (может отсутствовать), тип, цена в Легендариуме (L, только
// для псевдонорских навыков), родная категория и ступень (только для
// атанорских), требования в виде DAG других навыков (skill_requirement) и
// произвольные текстовые требования (custom_skill_requirement).
//
// category — родная категория I..VI (сдвиг по отношению к классу персонажа
// даёт эффективную категорию, по которой ищется цена в training_price).
// step — ступень внутри семейства: у 'basic' 0..3 (0 Основы, 1 Развитый,
// 2 Искусный, 3 Абсолютный); у 'mage' 0..4 (номер круга или магического
// навыка минус один).
struct Skill {
    int id = 0;
    int worldId = 0;
    std::string name;
    std::optional<int> classId;
    int typeId = 0;
    std::optional<int> legendariumCost;
    std::optional<int> category;
    std::optional<int> step;
    std::string description;
    std::vector<int> requiredSkillIds;     // DAG навыков-предпосылок
    std::vector<std::string> customRequirements;
};

}  // namespace model
