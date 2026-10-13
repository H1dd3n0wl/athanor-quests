#pragma once

#include "instances/Character.hpp"
#include "instances/ItemInstance.hpp"
#include "instances/Player.hpp"

#include <pqxx/pqxx>

#include <optional>
#include <utility>
#include <vector>

namespace repository {

// Составляющие листа персонажа — читаются одним заходом (loadSheetParts).
struct SheetParts {
    std::vector<model::ItemInstance> items;
    std::vector<std::pair<int, int>> equipment;      // слот -> экземпляр
    std::vector<std::pair<int, int>> artifactSlots;  // слот -> артефакт
    std::vector<std::pair<int, int>> branchPoints;   // ветка -> потрачено
    std::vector<int> skills;
    std::vector<int> spells;
    std::vector<int> artifacts;  // все, включая надетые
    std::vector<int> horses;
};

// Слой CRUD игрового состояния: игроки, персонажи, экземпляры предметов,
// связные таблицы (навыки/заклинания/артефакты/лошади), экипировка.
// Бизнес-ограничения не накладываются: корректность операций обеспечивают
// game-сервисы поверх DAO.
//
// Запись: одиночные методы сами открывают рабочую транзакцию; когда сервис
// пишет несколько строк (обучение, создание персонажа), он открывает одну
// транзакцию через connection() и передаёт её в перегрузки с параметром
// pqxx::transaction_base& tx — мультистрочная операция становится
// атомарной («всё или ничего») и дешевле по round-trip'ам.
class CharacterDao {
public:
    // Рабочий режим: DAO над открытым соединением БД.
    explicit CharacterDao(pqxx::connection& conn);
    // Тестовый режим: без соединения. Нужен юнит-тестам game-сервисов, которые
    // вызывают только check*-пути (работают по листу и Catalog, БД не трогают).
    // Любой CRUD-вызов в этом режиме бросает std::logic_error.
    CharacterDao();

    // Открытое соединение — для пакетной записи: сервис открывает одну
    // рабочую транзакцию pqxx::work(dao.connection()) и передаёт её в
    // методы с параметром tx. В тестовом режиме бросает std::logic_error.
    pqxx::connection& connection() const;

    // ---------- Игрок ----------
    int findOrCreatePlayer(int64_t telegramId, const std::string& displayName);
    std::optional<model::Player> findPlayer(int64_t telegramId) const;
    void setActiveCharacter(int playerId, std::optional<int> characterId);

    // ---------- Персонаж ----------
    int createCharacter(const model::Character& character);
    int createCharacter(pqxx::transaction_base& tx,
                        const model::Character& character);
    std::optional<model::Character> getCharacter(int id) const;
    std::vector<model::Character> charactersOf(int playerId) const;
    void setCharacterLocation(int id, int worldId,
                              std::optional<int> fractionId);
    // Пишет изменяемые поля листа: уровень, опыт, оба баланса (рр/сс),
    // Легендариум и текущую ману.
    void updateCharacter(const model::Character& character);
    void updateCharacter(pqxx::transaction_base& tx,
                         const model::Character& character);
    void removeCharacter(int id);

    // ---------- Лист персонажа ----------
    // Все составляющие листа одним заходом (3 запроса вместо восьми
    // отдельных чтений): предметы владельца, надетые вещи и артефакты,
    // навыки, заклинания, все артефакты, лошади, очки прокачки веток.
    SheetParts loadSheetParts(int characterId) const;

    // ---------- Очки прокачки по веткам ----------
    // Добавляет delta к потраченным очкам ветки (создание: +1) или создаёт
    // запись.
    void addBranchPoints(int characterId, int classId, int delta);
    void addBranchPoints(pqxx::transaction_base& tx, int characterId,
                         int classId, int delta);

    // ---------- Экземпляры предметов ----------
    int addItemInstance(int ownerId, int templateId);
    void removeItemInstance(int instanceId);

    // ---------- Навыки ----------
    bool hasSkill(int characterId, int skillId) const;
    void learnSkill(int characterId, int skillId);
    void learnSkill(pqxx::transaction_base& tx, int characterId, int skillId);
    void forgetSkill(int characterId, int skillId);

    // ---------- Заклинания ----------
    bool hasSpell(int characterId, int spellId) const;
    void learnSpell(int characterId, int spellId);
    void forgetSpell(int characterId, int spellId);

    // ---------- Артефакты ----------
    void addArtifact(int characterId, int artifactId);
    void removeArtifact(int characterId, int artifactId);
    // Ставит артефакт в слот / снимает (slot_id = NULL). Запись предполагает,
    // что строка character_artifact уже существует (сначала addArtifact).
    void equipArtifact(int characterId, int artifactId, int slotId);
    void unequipArtifact(int characterId, int artifactId);

    // ---------- Лошади ----------
    void addHorse(int characterId, int horseId);
    void removeHorse(int characterId, int horseId);

    // ---------- Экипировка ----------
    // Надевает экземпляр предмета в слот (заменяя прежний).
    void equip(int characterId, int slotId, int itemInstanceId);
    void unequip(int characterId, int slotId);

private:
    // Соединение для запросов; бросает std::logic_error в тестовом режиме.
    // const: ссылка нужна и из const-методов DAO (запрос меняет состояние
    // соединения, но не сам DAO).
    pqxx::connection& conn() const;
    pqxx::connection* conn_;
};

}  // namespace repository