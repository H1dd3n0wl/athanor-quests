#pragma once

#include "templates/Artifact.hpp"
#include "templates/ArtifactGroup.hpp"
#include "templates/ArtifactSlot.hpp"
#include "templates/CharacterClass.hpp"
#include "templates/Creature.hpp"
#include "templates/Element.hpp"
#include "templates/EquipmentSlot.hpp"
#include "templates/EquipmentType.hpp"
#include "templates/Fraction.hpp"
#include "templates/Gem.hpp"
#include "templates/Horse.hpp"
#include "templates/ItemTemplate.hpp"
#include "templates/Potion.hpp"
#include "templates/Rarity.hpp"
#include "templates/Skill.hpp"
#include "templates/SkillType.hpp"
#include "templates/Spell.hpp"
#include "templates/SpellType.hpp"
#include "templates/Stone.hpp"
#include "templates/TrainingPrice.hpp"
#include "templates/World.hpp"

#include <pqxx/pqxx>

#include <unordered_map>
#include <vector>

namespace repository {

// Поиск записи по id в векторе с индексом; nullptr, если id не найден.
// Две перегрузки: const-вектор даёт const-указатель (чтение), обычный —
// указатель на изменяемую запись (нужно загрузчику Catalog для раскрытия m:n).
template <typename T>
const T* byId(const std::vector<T>& vec,
              const std::unordered_map<int, size_t>& idx, int id) {
    auto it = idx.find(id);
    return it != idx.end() ? &vec[it->second] : nullptr;
}

template <typename T>
T* byId(std::vector<T>& vec, const std::unordered_map<int, size_t>& idx,
        int id) {
    auto it = idx.find(id);
    return it != idx.end() ? &vec[it->second] : nullptr;
}

// Кэш всех справочников мира в памяти. Read-only после загрузки;
// наполняется loadCatalog() одной транзакцией SELECT'ов (~4.6k строк).
struct Catalog {
    // Справочники.
    std::vector<model::World> worlds;
    std::vector<model::Rarity> rarities;
    std::vector<model::Element> elements;
    std::vector<model::CharacterClass> classes;
    std::vector<model::SkillType> skillTypes;
    std::vector<model::SpellType> spellTypes;
    std::vector<model::ArtifactSlot> artifactSlots;
    std::vector<model::ArtifactGroup> artifactGroups;
    std::vector<model::EquipmentSlot> equipmentSlots;
    std::vector<model::EquipmentType> equipmentTypes;

    // Игровые шаблоны (со связями m:n, раскрытыми в объекты).
    std::vector<model::Fraction> fractions;
    std::vector<model::Creature> creatures;
    std::vector<model::Horse> horses;
    std::vector<model::Artifact> artifacts;
    std::vector<model::ItemTemplate> items;
    std::vector<model::Stone> stones;
    std::vector<model::Gem> gems;
    std::vector<model::Potion> potions;
    std::vector<model::Spell> spells;
    std::vector<model::Skill> skills;
    std::vector<model::TrainingPrice> trainingPrices;

    // Индексы id -> позиция в соответствующем векторе.
    std::unordered_map<int, size_t> worldIdx;
    std::unordered_map<int, size_t> rarityIdx;
    std::unordered_map<int, size_t> elementIdx;
    std::unordered_map<int, size_t> classIdx;
    std::unordered_map<int, size_t> skillTypeIdx;
    std::unordered_map<int, size_t> spellTypeIdx;
    std::unordered_map<int, size_t> artifactSlotIdx;
    std::unordered_map<int, size_t> artifactGroupIdx;
    std::unordered_map<int, size_t> equipmentSlotIdx;
    std::unordered_map<int, size_t> equipmentTypeIdx;
    std::unordered_map<int, size_t> fractionIdx;
    std::unordered_map<int, size_t> creatureIdx;
    std::unordered_map<int, size_t> horseIdx;
    std::unordered_map<int, size_t> artifactIdx;
    std::unordered_map<int, size_t> itemIdx;
    std::unordered_map<int, size_t> stoneIdx;
    std::unordered_map<int, size_t> gemIdx;
    std::unordered_map<int, size_t> potionIdx;
    std::unordered_map<int, size_t> spellIdx;
    std::unordered_map<int, size_t> skillIdx;

    // Строит индексы по векторам (вызывается в конце loadCatalog()).
    void buildIndexes();
};

// Загружает все справочники одной транзакцией в оперативную память.
Catalog loadCatalog(pqxx::connection& conn);

}  // namespace repository