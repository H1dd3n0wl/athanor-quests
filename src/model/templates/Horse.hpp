#pragma once

#include <vector>
#include <optional>
#include <string>

namespace model {

// Лошадь: цена (NULL = не продаётся), редкость, присущие стихии.
struct Horse {
    int id = 0;
    int worldId = 0;
    std::string name;
    std::optional<int> cost;
    std::string costStatus;  // cost_status из CSV: "normal" либо пометка («Не продается», «Только для NPC.»)
    int rarityId = 0;
    std::string description;
    std::vector<int> elementIds;
};

}  // namespace model