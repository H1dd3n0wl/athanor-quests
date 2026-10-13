#pragma once

#include "dao/Catalog.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace game {

// Фильтры поиска по справочникам: 0 = значение не ограничено.
struct ItemFilter {
    int worldId = 0;
    int rarityId = 0;
};

struct SkillFilter {
    int classId = 0;
    int typeId = 0;
};

struct SpellFilter {
    int typeId = 0;
    int level = 0;
};

// Поиск по имени или описанию (регистронезависимое частичное совпадение;
// пустой запрос возвращает всю категорию) с учётом фильтров. Возвращает
// указатели на записи Catalog — время жизни совпадает со временем жизни
// Catalog. Все find* сравнивают запрос и с названием, и с описанием.
std::vector<const model::ItemTemplate*>
findItems(const repository::Catalog& cat, const std::string& query,
          const ItemFilter& filter = {});

std::vector<const model::Creature*>
findCreatures(const repository::Catalog& cat, const std::string& query,
              int worldId = 0);

std::vector<const model::Fraction*>
findFractions(const repository::Catalog& cat, const std::string& query,
              int worldId = 0);

std::vector<const model::Skill*>
findSkills(const repository::Catalog& cat, const std::string& query,
           const SkillFilter& filter = {});

std::vector<const model::Spell*>
findSpells(const repository::Catalog& cat, const std::string& query,
           const SpellFilter& filter = {});

std::vector<const model::Artifact*>
findArtifacts(const repository::Catalog& cat, const std::string& query,
              int slotId = 0);

std::vector<const model::Horse*>
findHorses(const repository::Catalog& cat, const std::string& query,
           int rarityId = 0);

std::vector<const model::Stone*>
findStones(const repository::Catalog& cat, const std::string& query);

std::vector<const model::Potion*>
findPotions(const repository::Catalog& cat, const std::string& query);

// Глобальный поиск по всем категориям сразу (имя + описание): результат —
// совпадения в каждой категории; пустой запрос возвращает все записи всех
// категорий, поэтому для пустой строки searchAll не предназначен.
// Указатели валидны, пока жив Catalog.
struct GlobalSearch {
    std::vector<const model::ItemTemplate*> items;
    std::vector<const model::Skill*> skills;
    std::vector<const model::Spell*> spells;
    std::vector<const model::Creature*> creatures;
    std::vector<const model::Fraction*> fractions;
    std::vector<const model::Horse*> horses;
    std::vector<const model::Stone*> stones;
    std::vector<const model::Potion*> potions;
    std::vector<const model::Artifact*> artifacts;

    // Суммарное число совпадений по всем категориям.
    std::size_t total() const;
};

GlobalSearch searchAll(const repository::Catalog& cat, const std::string& query);

}  // namespace game