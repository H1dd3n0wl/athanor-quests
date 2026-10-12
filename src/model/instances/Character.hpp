#pragma once

#include <optional>
#include <string>

namespace model {

// Игровой персонаж. Всегда находится ровно в одном мире (worldId);
// fraction_id может отсутствовать (не привязан/нейтрал). classId — родной
// класс (у новых персонажей обязателен).
//
// Уровень — кэш: level = сумма потраченных очков прокачки по веткам
// (character_branch_points); пересчитывается CharacterService. Валюта в БД
// не хранится: moneyPp (Атанор) и moneyCc (Псевдонор) — два независимых
// баланса, активный выбирается по world_id при выводе; legendariumAmount —
// Легендариум (L), тратится только на псевдонорские навыки. mana — текущий
// запас (максимум = 10 x число кругов, вычисляется в CharacterSheet).
// Все величины меняются решениями гейммастера и фиксируются через бота.
struct Character {
    int id = 0;
    int playerId = 0;
    int worldId = 0;
    std::optional<int> fractionId;
    std::optional<int> classId;
    std::string name;
    int level = 1;
    int exp = 0;
    int moneyPp = 0;
    int moneyCc = 0;
    int legendariumAmount = 0;
    int mana = 0;
    std::string description;
};

}  // namespace model