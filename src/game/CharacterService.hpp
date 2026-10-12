#pragma once

#include "dao/CharacterDao.hpp"
#include "instances/CharacterSheet.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace game {

// Создание и загрузка агрегата персонажа (CharacterSheet) поверх CharacterDao.
// Лист собирается только из игрового состояния (V2-таблицы); справочные
// шаблоны сюда не копируются — их резолвит Catalog по id.
class CharacterService {
public:
    explicit CharacterService(repository::CharacterDao& dao);

    // Создаёт персонажа в БД и возвращает его (пока пустой) лист.
    model::CharacterSheet createCharacter(const model::Character& character);

    // Собирает лист по id персонажа; nullopt, если персонажа нет.
    std::optional<model::CharacterSheet> loadSheet(int characterId) const;

    std::vector<model::Character> charactersOf(int playerId) const;

    // Делает персонажа активным у игрока и возвращает его лист.
    std::optional<model::CharacterSheet> selectActive(int playerId,
                                                      int characterId) const;

    // Лист активного персонажа игрока (по telegram_id); nullopt, если
    // активный персонаж не выбран или не существует.
    std::optional<model::CharacterSheet> activeSheet(int64_t telegramId) const;

private:
    // Дозагружает в лист инвентарь, экипировку и изученные сущности.
    void fillSheet(model::CharacterSheet& sheet) const;

    repository::CharacterDao& dao_;
};

}  // namespace game
