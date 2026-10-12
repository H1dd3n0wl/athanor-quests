#pragma once

#include <optional>
#include <string>

namespace model {

// Игровой персонаж. Всегда находится ровно в одном мире (worldId);
// fraction_id может отсутствовать (не привязан/нейтрал). level/exp/money
// меняются решениями гейммастера и фиксируются через бота.
struct Character {
    int id = 0;
    int playerId = 0;
    int worldId = 0;
    std::optional<int> fractionId;
    std::string name;
    int level = 1;
    int exp = 0;
    int money = 0;
    std::string description;
};

}  // namespace model