#pragma once

#include <optional>
#include <string>

namespace model {

// Игровой персонаж. Всегда находится ровно в одном мире (worldId);
// fraction_id может отсутствовать (не привязан/нейтрал). classId — родной
// класс (у новых персонажей обязателен).
//
// Уровень — кэш: level = сумма потраченных очков прокачки по веткам
// (character_branch_points); считает game::refreshLevel (game/ClassRules.cpp),
// сохраняется updateCharacter через сервисы game. Два независимых баланса, оба
// хранятся в БД: moneyPp — рр (Атанор), moneyCc — сс (Псевдонор); в карточке
// выводятся вместе, а какая валюта оплачивает обучение, определяется по
// worldId (см. TrainingService). legendariumAmount — Легендариум (L),
// тратится только на псевдонорские навыки. mana — текущий запас (максимум =
// 10 x число кругов, вычисляется в CharacterSheet). Балансы, Легендариум,
// мана, опыт, уровень и очки прокачки меняются через сервисы game (решения
// гейммастера); name и description задаются при создании персонажа.
struct Character {
    int id = 0;
    int playerId = 0;
    int worldId = 0;
    std::optional<int> fractionId;
    std::optional<int> classId;
    std::string name;
    int level = 1;
    // Опыт: только переносится в колонку exp (CharacterDao); игровая логика
    // его не вычисляет и не проверяет — уровень считается из очков прокачки.
    int exp = 0;
    int moneyPp = 0;
    int moneyCc = 0;
    int legendariumAmount = 0;
    int mana = 0;
    std::string description;
};

}  // namespace model