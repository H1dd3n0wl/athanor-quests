#pragma once

#include "instances/Character.hpp"
#include "instances/ItemInstance.hpp"

#include <map>
#include <vector>

namespace model {

// Центральный агрегат персонажа: сам персонаж и всё, чем он владеет.
// Собирается CharacterService (game) из CharacterDao; служит входной точкой
// для сервисов тренировки/инвентаря. Хранит только id справочных записей —
// шаблоны (item_template, skill, spell, ...) подтягиваются из Catalog.
struct CharacterSheet {
    Character character;

    // Инвентарь целиком, включая надетые экземпляры (защита от потери ссылки
    // при экипировке). Надетые дополнительно перечислены в equipment.
    std::vector<ItemInstance> items;
    std::map<int, int> equipment;  // equipment_slot_id -> item_instance.id

    std::vector<int> skillIds;
    std::vector<int> spellIds;
    // Все артефакты, которыми владеет персонаж; надетые дополнительно
    // перечислены в artifactSlots (слот NULL в character_artifact = не надет).
    std::vector<int> artifactIds;
    std::map<int, int> artifactSlots;  // artifact_slot_id -> artifact_id
    std::vector<int> horseIds;

    // Круги магии среди изученных навыков (classId = Маг, тип Основной,
    // имя «N-ый круг магии X»). Классифицирует CharacterService при сборке
    // листа; по кругам считается максимум маны.
    std::vector<int> circleIds;

    // Потраченные очки прокачки по веткам: class_id -> spent. Уровень —
    // кэш суммы этих очков по всем веткам.
    std::map<int, int> branchPoints;

    // Маг, ещё не выбравший начальный круг (выдаётся гейммастером отдельным
    // шагом — grantSkillGm). Чисто подсказка для UI, в БД не хранится.
    bool pendingCircleChoice = false;

    // --- Запросы к составу листа (без обращения к БД) ---
    bool hasSkill(int skillId) const;
    bool hasSpell(int spellId) const;
    bool hasArtifact(int artifactId) const;
    bool hasHorse(int horseId) const;

    // Максимум маны: 10 за каждый изученный круг магии.
    int maxMana() const;
    // Сумма потраченных очков прокачки по всем веткам (= уровень).
    int spentPoints() const;

    // Экземпляр по id или nullptr, если его нет в инвентаре.
    const ItemInstance* findItem(int itemInstanceId) const;
    // Экземпляр, надетый в слот (nullptr, если слот пуст).
    const ItemInstance* itemInSlot(int equipmentSlotId) const;
    // Надет ли экземпляр хотя бы в один слот.
    bool isEquipped(int itemInstanceId) const;
};

}  // namespace model
