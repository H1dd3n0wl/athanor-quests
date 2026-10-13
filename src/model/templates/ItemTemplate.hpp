#pragma once

#include <map>
#include <vector>
#include <optional>
#include <string>

namespace model {

// Шаблон предмета: цена (NULL = не продаётся), редкость, стихии, страны
// продажи (item_fraction), требуемые камни-ингредиенты (item_stone),
// тип экипировки (NULL = предмет не является экипировкой).
struct ItemTemplate {
    int id = 0;
    int worldId = 0;
    std::string name;
    std::optional<int> cost;
    // cost_status из CSV: пометка цены («Не продается», «Договорная цена»,
    // …); при пустом cost в карточке не выводится.
    std::string costStatus;
    int rarityId = 0;
    // Тип экипировки (equipment_type: Helmet/Chest/Legs/Boots/Weapon/
    // Shield/Other); слот надевания определяется по имени типа.
    std::optional<int> equipmentTypeId;
    std::string description;
    std::vector<int> elementIds;
    std::vector<int> fractionIds;                    // где продаётся
    std::map<int, int> requiredStones;               // stone_id -> количество
};

}  // namespace model