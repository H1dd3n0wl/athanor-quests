#pragma once

#include "instances/Character.hpp"
#include "instances/ItemInstance.hpp"

#include <map>
#include <vector>

namespace model {

// Имущество, оставшееся в другом мире после перехода через портал.
// Вещи, артефакты и лошади не переносятся между мирами: они лежат там,
// где были, и доступны только из этого мира. Лист текущего мира хранит
// только «своё», а всё прочее собирается здесь — для сводки в шапке и
// экрана «что осталось в другом мире».
struct ElsewhereWorld {
    int worldId = 0;  // 0 — вне мира (склад/в пути, world_id NULL)
    std::vector<ItemInstance> items;  // включая надетые
    std::map<int, int> equipment;     // слот -> экземпляр (надетое там)
    std::vector<int> artifactIds;
    std::map<int, int> artifactSlots;  // слот -> артефакт (надетое там)
    std::vector<int> horseIds;
};

// Центральный агрегат персонажа: сам персонаж и всё, чем он владеет в
// текущем мире. Собирается CharacterService (game) из CharacterDao; служит
// входной точкой для сервисов тренировки/инвентаря. Справочные записи в лист
// не копируются: навыки, заклинания, артефакты, лошади, круги и ветки
// хранятся как id, сами шаблоны берутся из repository::Catalog; целиком
// здесь лежат только Character и экземпляры предметов (ItemInstance).
struct CharacterSheet {
    Character character;

    // Все экземпляры предметов владельца в текущем мире лежат здесь
    // значениями: инвентарь, поиск и слоты работают без запросов к БД;
    // equipment лишь отмечает, какой экземпляр надет в какой слот.
    std::vector<ItemInstance> items;
    std::map<int, int> equipment;  // equipment_slot_id -> item_instance.id

    std::vector<int> skillIds;
    std::vector<int> spellIds;
    // Все артефакты текущего мира; надетые дополнительно перечислены в
    // artifactSlots (слот NULL в character_artifact = не надет).
    std::vector<int> artifactIds;
    std::map<int, int> artifactSlots;  // artifact_slot_id -> artifact_id
    std::vector<int> horseIds;

    // Имущество, оставшееся в других мирах (после портала). Каждый мир
    // показывается сводкой и отдельным экраном; в лист текущего мира оно
    // не попадает. Пусто, пока персонаж не путешествовал.
    std::vector<ElsewhereWorld> elsewhere;

    // Круги магии среди изученных навыков (classId = Маг, тип Основной,
    // имя «N-ый круг магии X»). Заполняет game::refreshCircles
    // (game/ClassRules.cpp); вызывается CharacterService (сборка листа,
    // создание персонажа, выдача навыка гейммастером) и TrainingService
    // (после обучения). По числу кругов считается maxMana().
    std::vector<int> circleIds;

    // Потраченные очки прокачки по веткам: class_id -> spent. Уровень —
    // кэш суммы этих очков по всем веткам.
    std::map<int, int> branchPoints;

    // Маг, не выбравший начальный круг: его выдаёт гейммастер отдельным
    // шагом — game::CharacterService::grantSkillGm. Подсказка для UI,
    // в БД не хранится.
    bool pendingCircleChoice = false;

    // --- Запросы к составу листа (без обращения к БД) ---
    bool hasSkill(int skillId) const;
    bool hasSpell(int spellId) const;
    bool hasArtifact(int artifactId) const;
    bool hasHorse(int horseId) const;

    // Имущество другого мира (nullptr — в этом мире у персонажа ничего нет).
    const ElsewhereWorld* elsewhereFor(int worldId) const;

    // Принадлежит ли артефакт персонажу в любом мире. Выдача артефакта —
    // «не-дубликат» на уровне персонажа (PK character_artifact), поэтому
    // после перехода через портал повторно выдать тот же артефакт нельзя,
    // хотя в текущем мире его и не видно.
    bool ownsArtifactAnywhere(int artifactId) const;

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
