#pragma once

#include <string>

namespace model {

// Справочник драгоценных камней. Загружается в Catalog::gems; игровой
// логикой и ботом не используется (таблица gem в prepared_data пуста).
struct Gem {
    int id = 0;
    std::string name;
    int rarityId = 0;
    std::string description;
};

}  // namespace model