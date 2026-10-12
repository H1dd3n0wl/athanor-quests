#pragma once

#include <map>
#include <vector>
#include <optional>
#include <string>

namespace model {

// Шаблон предмета: цена (NULL = не продаётся), редкость, стихии, страны
// продажи (item_fraction), требуемые камни-ингредиенты (item_stone).
struct ItemTemplate {
    int id = 0;
    int worldId = 0;
    std::string name;
    std::optional<int> cost;
    std::string costStatus;
    int rarityId = 0;
    std::string description;
    std::vector<int> elementIds;
    std::vector<int> fractionIds;                    // где продаётся
    std::map<int, int> requiredStones;               // stone_id -> количество
};

}  // namespace model