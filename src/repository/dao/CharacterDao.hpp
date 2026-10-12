#pragma once

#include "instances/Character.hpp"
#include "instances/ItemInstance.hpp"
#include "instances/Player.hpp"

#include <pqxx/pqxx>

#include <optional>
#include <utility>
#include <vector>

namespace repository {

// Слой CRUD игрового состояния: игроки, персонажи, экземпляры предметов,
// связные таблицы (навыки/заклинания/артефакты/лошади), экипировка.
// Переменные состояния меняются только решениями гейммастера; сам DAO
// никаких ограничений не накладывает.
class CharacterDao {
public:
    explicit CharacterDao(pqxx::connection& conn);

    // ---------- Игрок ----------
    int findOrCreatePlayer(int64_t telegramId, const std::string& displayName);
    std::optional<model::Player> findPlayer(int64_t telegramId) const;
    void setActiveCharacter(int playerId, std::optional<int> characterId);

    // ---------- Персонаж ----------
    int createCharacter(const model::Character& character);
    std::optional<model::Character> getCharacter(int id) const;
    std::vector<model::Character> charactersOf(int playerId) const;
    void setCharacterLocation(int id, int worldId,
                              std::optional<int> fractionId);
    // Пишет изменяемые поля листа: уровень, опыт, оба баланса (рр/сс),
    // Легендариум и текущую ману.
    void updateCharacter(const model::Character& character);
    void removeCharacter(int id);

    // ---------- Очки прокачки по веткам ----------
    // Добавляет delta к потраченным очкам ветки (создание: +1) или создаёт
    // запись. Пары (class_id, spent).
    void addBranchPoints(int characterId, int classId, int delta);
    std::vector<std::pair<int, int>> branchPointsOf(int characterId) const;

    // ---------- Экземпляры предметов ----------
    int addItemInstance(int ownerId, int templateId);
    std::vector<model::ItemInstance> itemsOf(int ownerId) const;
    void removeItemInstance(int instanceId);

    // ---------- Навыки ----------
    bool hasSkill(int characterId, int skillId) const;
    void learnSkill(int characterId, int skillId);
    void forgetSkill(int characterId, int skillId);
    std::vector<int> skillsOf(int characterId) const;

    // ---------- Заклинания ----------
    bool hasSpell(int characterId, int spellId) const;
    void learnSpell(int characterId, int spellId);
    void forgetSpell(int characterId, int spellId);
    std::vector<int> spellsOf(int characterId) const;

    // ---------- Артефакты ----------
    void addArtifact(int characterId, int artifactId);
    void removeArtifact(int characterId, int artifactId);
    std::vector<int> artifactsOf(int characterId) const;
    // Пары (slot_id, artifact_id) надетых артефактов (slot_id NOT NULL).
    std::vector<std::pair<int, int>> artifactSlotsOf(int characterId) const;
    // Ставит артефакт в слот / снимает (slot_id = NULL). Запись предполагает,
    // что строка character_artifact уже существует (сначала addArtifact).
    void equipArtifact(int characterId, int artifactId, int slotId);
    void unequipArtifact(int characterId, int artifactId);

    // ---------- Лошади ----------
    void addHorse(int characterId, int horseId);
    void removeHorse(int characterId, int horseId);
    std::vector<int> horsesOf(int characterId) const;

    // ---------- Экипировка ----------
    // Надевает экземпляр предмета в слот (заменяя прежний).
    void equip(int characterId, int slotId, int itemInstanceId);
    void unequip(int characterId, int slotId);
    // Пары (slot_id, item_instance_id).
    std::vector<std::pair<int, int>> equipmentOf(int characterId) const;

private:
    pqxx::connection& conn_;
};

}  // namespace repository