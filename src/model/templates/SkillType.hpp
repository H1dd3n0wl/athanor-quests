#pragma once

#include <string>

namespace model {

// Тип навыка (Фундаментальный/Основной/Дополнительный).
struct SkillType {
    int id = 0;
    std::string name;
};

}  // namespace model