#pragma once

#include "instances/Character.hpp"
#include "instances/ItemInstance.hpp"
#include "instances/Player.hpp"

#include <pqxx/pqxx>

#include <optional>
#include <utility>
#include <vector>

namespace repository {

// Пара «где лежит»: мир и id артефакта/лошади.
struct OwnedRow {
    int worldId = 0;
    int id = 0;
};

// Надетое: мир, слот и id предмета/артефакта.
struct SlotRow {
    int worldId = 0;
    int slotId = 0;
    int id = 0;
};

// Составляющие листа персонажа — читаются одним заходом (loadSheetParts).
// Все строки приходят с миром: лист собирает «своё» для текущего мира
// (character.world_id), остальное уходит в model::CharacterSheet::elsewhere.
struct SheetParts {
    std::vector<model::ItemInstance> items;  // все миры, worldId заполнен
    std::vector<SlotRow> equipment;          // надетые предметы (все миры)
    std::vector<OwnedRow> artifacts;         // все артефакты (все миры)
    std::vector<SlotRow> artifactSlots;      // надетые артефакты (все миры)
    std::vector<OwnedRow> horses;            // все лошади (все миры)
    std::vector<std::pair<int, int>> branchPoints;  // ветка -> потрачено
    // Знания и сила с персонажем: навыки и заклинания миром не ограничены.
    std::vector<int> skills;
    std::vector<int> spells;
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
    // Все составляющие листа одним заходом (4 запроса вместо девяти
    // отдельных чтений): предметы всех миров, надетые вещи и артефакты
    // (с миром), навыки, заклинания, все артефакты, лошади, очки веток.
    // Разделение «текущий мир / другой мир» — на стороне game
    // (CharacterService::fillSheet).
    SheetParts loadSheetParts(int characterId) const;

    // ---------- Очки прокачки по веткам ----------
    // Добавляет delta к потраченным очкам ветки (создание: +1) или создаёт
    // запись.
    void addBranchPoints(int characterId, int classId, int delta);
    void addBranchPoints(pqxx::transaction_base& tx, int characterId,
                         int classId, int delta);

    // ---------- Экземпляры предметов ----------
    // Новый экземпляр появляется в мире владельца; worldId задаётся явно,
    // когда предмет кладут в другой мир (демо-сцена, склад).
    int addItemInstance(int ownerId, int templateId,
                        std::optional<int> worldId = std::nullopt);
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
    // Выдача кладёт артефакт в текущий мир персонажа; слоты и снятие
    // действуют только в пределах этого мира (в другом мире — свои слоты).
    void addArtifact(int characterId, int artifactId);
    void removeArtifact(int characterId, int artifactId);
    // Ставит артефакт в слот / снимает (slot_id = NULL). Запись предполагает,
    // что строка character_artifact уже существует (сначала addArtifact).
    void equipArtifact(int characterId, int artifactId, int slotId);
    void unequipArtifact(int characterId, int artifactId);

    // ---------- Лошади ----------
    // Лошади не проходят портал: выдача — в текущем мире персонажа.
    void addHorse(int characterId, int horseId);
    void removeHorse(int characterId, int horseId);

    // ---------- Экипировка ----------
    // Надевает экземпляр предмета в слот своего мира (заменяя прежний
    // предмет этого слота в том же мире). Снятие действует в текущем мире.
    void equip(int characterId, int slotId, int itemInstanceId);
    void unequip(int characterId, int slotId);

    // ---------- Произвольные строки инвентаря (V7) ----------
    // Текстовые записи игрока, не привязанные к справочнику предметов.
    // Как и предметы, привязаны к миру: пишет бот в мир персонажа.
    std::vector<std::string> freeNotes(int characterId, int worldId) const;
    void addFreeNote(int characterId, int worldId, const std::string& note);

private:
    // Соединение для запросов; бросает std::logic_error в тестовом режиме.
    // const: ссылка нужна и из const-методов DAO (запрос меняет состояние
    // соединения, но не сам DAO).
    pqxx::connection& conn() const;
    pqxx::connection* conn_;
};

}  // namespace repository