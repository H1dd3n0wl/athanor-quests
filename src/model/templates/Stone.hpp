#pragma once

#include <string>

namespace model {

// Справочник камней (таблица stone): редкость и описание; отдельного поля
// стихии нет, её упоминание живёт в description.
struct Stone {
    int id = 0;
    std::string name;
    int rarityId = 0;
    std::string description;
};

}  // namespace model