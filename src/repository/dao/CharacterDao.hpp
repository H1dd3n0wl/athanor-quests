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
    void setCharacterStats(int id, int level, int exp, int money);
    void removeCharacter(int id);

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