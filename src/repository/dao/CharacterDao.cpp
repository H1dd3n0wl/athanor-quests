#include "dao/CharacterDao.hpp"

#include <stdexcept>

namespace repository {

namespace {

// Параметризованный запрос: в libpqxx 7.10 exec_params() помечен deprecated
// в пользу exec(query, params{...}). Обёртка сохраняет компактный вызов.
template <typename... Args>
pqxx::result exec_params(pqxx::transaction_base& tx, std::string_view sql,
                         Args&&... args) {
    return tx.exec(sql, pqxx::params{std::forward<Args>(args)...});
}

}  // namespace

CharacterDao::CharacterDao(pqxx::connection& conn) : conn_(&conn) {}

CharacterDao::CharacterDao() : conn_(nullptr) {}

pqxx::connection& CharacterDao::conn() const {
    if (!conn_)
        throw std::logic_error(
            "CharacterDao: соединение не задано (тестовый режим без БД)");
    return *conn_;
}

pqxx::connection& CharacterDao::connection() const { return conn(); }

int CharacterDao::findOrCreatePlayer(int64_t telegramId,
                                     const std::string& displayName) {
    pqxx::work work(conn());
    const pqxx::result existing = exec_params(work, 
        "SELECT id FROM player WHERE telegram_id = $1", telegramId);
    if (!existing.empty()) {
        const int id = existing[0][0].as<int>();
        work.commit();
        return id;
    }
    const pqxx::result created = exec_params(work, 
        "INSERT INTO player (telegram_id, display_name) VALUES ($1, $2) "
        "RETURNING id",
        telegramId, displayName);
    const int id = created[0][0].as<int>();
    work.commit();
    return id;
}

std::optional<model::Player>
CharacterDao::findPlayer(int64_t telegramId) const {
    pqxx::nontransaction tx(conn());
    const pqxx::result rows = exec_params(tx, 
        "SELECT id, telegram_id, display_name, active_character_id "
        "FROM player WHERE telegram_id = $1",
        telegramId);
    if (rows.empty()) return std::nullopt;
    const auto& r = rows[0];
    model::Player p;
    p.id = r["id"].as<int>();
    p.telegramId = r["telegram_id"].as<int64_t>();
    p.displayName = r["display_name"].as<std::string>();
    if (!r["active_character_id"].is_null())
        p.activeCharacterId = r["active_character_id"].as<int>();
    return p;
}

void CharacterDao::setActiveCharacter(int playerId,
                                      std::optional<int> characterId) {
    pqxx::work work(conn());
    // Пустой optional -> SQL NULL (pqxx конвертирует сам).
    exec_params(work, "UPDATE player SET active_character_id = $2 "
                     "WHERE id = $1",
                     playerId, characterId);
    work.commit();
}

int CharacterDao::createCharacter(const model::Character& chr) {
    pqxx::work work(conn());
    const int id = createCharacter(work, chr);
    work.commit();
    return id;
}

int CharacterDao::createCharacter(pqxx::transaction_base& tx,
                                  const model::Character& chr) {
    const pqxx::result created = exec_params(tx, 
        "INSERT INTO character (player_id, world_id, fraction_id, class_id, "
        "name, level, exp, money_pp, money_cc, legendarium_amount, mana, "
        "description) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, "
        "$12) RETURNING id",
        chr.playerId, chr.worldId,
        chr.fractionId,  // пустой optional -> SQL NULL
        chr.classId,     // у новых персонажей задан (см. CharacterService)
        chr.name, chr.level, chr.exp, chr.moneyPp, chr.moneyCc,
        chr.legendariumAmount, chr.mana, chr.description);
    return created[0][0].as<int>();
}

std::optional<model::Character>
CharacterDao::getCharacter(int id) const {
    pqxx::nontransaction tx(conn());
    const pqxx::result rows = exec_params(tx, 
        "SELECT id, player_id, world_id, fraction_id, class_id, name, level, "
        "exp, money_pp, money_cc, legendarium_amount, mana, description "
        "FROM character WHERE id = $1",
        id);
    if (rows.empty()) return std::nullopt;
    const auto& r = rows[0];
    model::Character chr;
    chr.id = r["id"].as<int>();
    chr.playerId = r["player_id"].as<int>();
    chr.worldId = r["world_id"].as<int>();
    if (!r["fraction_id"].is_null())
        chr.fractionId = r["fraction_id"].as<int>();
    if (!r["class_id"].is_null())
        chr.classId = r["class_id"].as<int>();
    chr.name = r["name"].as<std::string>();
    chr.level = r["level"].as<int>();
    chr.exp = r["exp"].as<int>();
    chr.moneyPp = r["money_pp"].as<int>();
    chr.moneyCc = r["money_cc"].as<int>();
    chr.legendariumAmount = r["legendarium_amount"].as<int>();
    chr.mana = r["mana"].as<int>();
    chr.description = r["description"].as<std::string>();
    return chr;
}

std::vector<model::Character>
CharacterDao::charactersOf(int playerId) const {
    pqxx::nontransaction tx(conn());
    const pqxx::result rows = exec_params(tx, 
        "SELECT id, player_id, world_id, fraction_id, class_id, name, level, "
        "exp, money_pp, money_cc, legendarium_amount, mana, description "
        "FROM character WHERE player_id = $1 ORDER BY id",
        playerId);
    std::vector<model::Character> out;
    out.reserve(rows.size());
    for (const auto& r : rows) {
        model::Character chr;
        chr.id = r["id"].as<int>();
        chr.playerId = r["player_id"].as<int>();
        chr.worldId = r["world_id"].as<int>();
        if (!r["fraction_id"].is_null())
            chr.fractionId = r["fraction_id"].as<int>();
        if (!r["class_id"].is_null())
            chr.classId = r["class_id"].as<int>();
        chr.name = r["name"].as<std::string>();
        chr.level = r["level"].as<int>();
        chr.exp = r["exp"].as<int>();
        chr.moneyPp = r["money_pp"].as<int>();
        chr.moneyCc = r["money_cc"].as<int>();
        chr.legendariumAmount = r["legendarium_amount"].as<int>();
        chr.mana = r["mana"].as<int>();
        chr.description = r["description"].as<std::string>();
        out.push_back(std::move(chr));
    }
    return out;
}

void CharacterDao::setCharacterLocation(int id, int worldId,
                                        std::optional<int> fractionId) {
    pqxx::work work(conn());
    exec_params(work, "UPDATE character SET world_id = $2, fraction_id = $3 "
                     "WHERE id = $1",
                     id, worldId,
                     fractionId);  // пустой optional -> SQL NULL
    work.commit();
}

void CharacterDao::updateCharacter(const model::Character& chr) {
    pqxx::work work(conn());
    updateCharacter(work, chr);
    work.commit();
}

void CharacterDao::updateCharacter(pqxx::transaction_base& tx,
                                   const model::Character& chr) {
    exec_params(tx, "UPDATE character SET level = $2, exp = $3, "
                    "money_pp = $4, money_cc = $5, "
                    "legendarium_amount = $6, mana = $7 WHERE id = $1",
                chr.id, chr.level, chr.exp, chr.moneyPp, chr.moneyCc,
                chr.legendariumAmount, chr.mana);
}

void CharacterDao::addBranchPoints(int characterId, int classId, int delta) {
    pqxx::work work(conn());
    addBranchPoints(work, characterId, classId, delta);
    work.commit();
}

void CharacterDao::addBranchPoints(pqxx::transaction_base& tx,
                                   int characterId, int classId, int delta) {
    exec_params(tx, "INSERT INTO character_branch_points "
                    "(character_id, class_id, spent) VALUES ($1, $2, $3) "
                    "ON CONFLICT (character_id, class_id) "
                    "DO UPDATE SET spent = character_branch_points.spent "
                    "              + EXCLUDED.spent",
                characterId, classId, delta);
}

SheetParts CharacterDao::loadSheetParts(int characterId) const {
    pqxx::nontransaction tx(conn());
    SheetParts out;

    // Экземпляры предметов владельца — все миры: мир нужен, чтобы отделить
    // имущество текущего мира от оставленного за порталом.
    const pqxx::result items = exec_params(tx, 
        "SELECT id, template_id, world_id, durability FROM item_instance "
        "WHERE owner_id = $1 ORDER BY id",
        characterId);
    out.items.reserve(items.size());
    for (const auto& r : items) {
        model::ItemInstance item;
        item.id = r["id"].as<int>();
        item.templateId = r["template_id"].as<int>();
        item.ownerId = characterId;
        if (!r["world_id"].is_null())
            item.worldId = r["world_id"].as<int>();
        if (!r["durability"].is_null())
            item.durability = r["durability"].as<int>();
        out.items.push_back(std::move(item));
    }

    // Надетое: 0 — предмет (мир, слот, экземпляр), 1 — артефакт
    // (мир, слот, артефакт).
    const pqxx::result slots = exec_params(tx, 
        "SELECT 0, world_id, equipment_slot_id, item_instance_id "
        "FROM character_equipment WHERE character_id = $1 "
        "UNION ALL "
        "SELECT 1, world_id, slot_id, artifact_id FROM character_artifact "
        "WHERE character_id = $1 AND slot_id IS NOT NULL "
        "ORDER BY 1, 2, 3",
        characterId);
    for (const auto& r : slots) {
        SlotRow row{r[1].as<int>(), r[2].as<int>(), r[3].as<int>()};
        if (r[0].as<int>() == 0)
            out.equipment.push_back(row);
        else
            out.artifactSlots.push_back(row);
    }

    // Связные сущности одним запросом вместо трёх: 0 — артефакт,
    // 1 — лошадь (обе с миром), 2 — очки ветки (мир не нужен).
    const pqxx::result ids = exec_params(tx, 
        "SELECT 0, world_id, artifact_id, NULL::int FROM character_artifact "
        "WHERE character_id = $1 "
        "UNION ALL "
        "SELECT 1, world_id, horse_id, NULL::int FROM character_horse "
        "WHERE character_id = $1 "
        "UNION ALL "
        "SELECT 2, 0, class_id, spent FROM character_branch_points "
        "WHERE character_id = $1 "
        "ORDER BY 1, 2, 3",
        characterId);
    for (const auto& r : ids) {
        switch (r[0].as<int>()) {
            case 0:
                out.artifacts.push_back(
                    OwnedRow{r[1].as<int>(), r[2].as<int>()});
                break;
            case 1:
                out.horses.push_back(
                    OwnedRow{r[1].as<int>(), r[2].as<int>()});
                break;
            default:
                out.branchPoints.emplace_back(r[2].as<int>(), r[3].as<int>());
                break;
        }
    }

    // Знания миром не ограничены — читаются отдельно, без world_id.
    const pqxx::result knowledge = exec_params(tx, 
        "SELECT 0, skill_id FROM character_skill WHERE character_id = $1 "
        "UNION ALL "
        "SELECT 1, spell_id FROM character_spell WHERE character_id = $1 "
        "ORDER BY 1, 2",
        characterId);
    for (const auto& r : knowledge) {
        (r[0].as<int>() == 0 ? out.skills : out.spells)
            .push_back(r[1].as<int>());
    }
    return out;
}

void CharacterDao::removeCharacter(int id) {
    pqxx::work work(conn());
    exec_params(work, "DELETE FROM character WHERE id = $1", id);
    work.commit();
}

int CharacterDao::addItemInstance(int ownerId, int templateId,
                                 std::optional<int> worldId) {
    pqxx::work work(conn());
    // Мир по умолчанию — мир владельца: новая вещь появляется там, где
    // персонаж находится сейчас. Явный worldId нужен для склада и демо.
    const pqxx::result created = exec_params(work, 
        "INSERT INTO item_instance (template_id, owner_id, world_id) "
        "SELECT $1, c.id, COALESCE($3::int, c.world_id) FROM character c "
        "WHERE c.id = $2 RETURNING id",
        templateId, ownerId, worldId);
    if (created.empty()) {  // владельца нет — предмет выдавать некуда
        work.commit();
        return 0;
    }
    const int id = created[0][0].as<int>();
    work.commit();
    return id;
}

void CharacterDao::removeItemInstance(int instanceId) {
    pqxx::work work(conn());
    exec_params(work, "DELETE FROM item_instance WHERE id = $1", instanceId);
    work.commit();
}

bool CharacterDao::hasSkill(int characterId, int skillId) const {
    pqxx::nontransaction tx(conn());
    const pqxx::result rows = exec_params(tx, 
        "SELECT 1 FROM character_skill WHERE character_id = $1 AND skill_id = "
        "$2",
        characterId, skillId);
    return !rows.empty();
}

void CharacterDao::learnSkill(int characterId, int skillId) {
    pqxx::work work(conn());
    learnSkill(work, characterId, skillId);
    work.commit();
}

void CharacterDao::learnSkill(pqxx::transaction_base& tx, int characterId,
                              int skillId) {
    exec_params(tx, "INSERT INTO character_skill (character_id, skill_id) "
                    "VALUES ($1, $2) ON CONFLICT DO NOTHING",
                characterId, skillId);
}

void CharacterDao::forgetSkill(int characterId, int skillId) {
    pqxx::work work(conn());
    exec_params(work, "DELETE FROM character_skill WHERE character_id = $1 AND "
                     "skill_id = $2",
                     characterId, skillId);
    work.commit();
}

bool CharacterDao::hasSpell(int characterId, int spellId) const {
    pqxx::nontransaction tx(conn());
    const pqxx::result rows = exec_params(tx, 
        "SELECT 1 FROM character_spell WHERE character_id = $1 AND spell_id = "
        "$2",
        characterId, spellId);
    return !rows.empty();
}

void CharacterDao::learnSpell(int characterId, int spellId) {
    pqxx::work work(conn());
    exec_params(work, "INSERT INTO character_spell (character_id, spell_id) "
                     "VALUES ($1, $2) ON CONFLICT DO NOTHING",
                     characterId, spellId);
    work.commit();
}

void CharacterDao::forgetSpell(int characterId, int spellId) {
    pqxx::work work(conn());
    exec_params(work, "DELETE FROM character_spell WHERE character_id = $1 AND "
                     "spell_id = $2",
                     characterId, spellId);
    work.commit();
}

void CharacterDao::addArtifact(int characterId, int artifactId) {
    pqxx::work work(conn());
    // Артефакт выдаётся в текущий мир персонажа.
    exec_params(work, "INSERT INTO character_artifact (character_id, "
                     "artifact_id, world_id) "
                     "SELECT $1, $2, world_id FROM character WHERE id = $1 "
                     "ON CONFLICT DO NOTHING",
                     characterId, artifactId);
    work.commit();
}

void CharacterDao::removeArtifact(int characterId, int artifactId) {
    pqxx::work work(conn());
    exec_params(work, "DELETE FROM character_artifact WHERE character_id = $1 "
                     "AND artifact_id = $2",
                     characterId, artifactId);
    work.commit();
}

void CharacterDao::equipArtifact(int characterId, int artifactId,
                                 int slotId) {
    pqxx::work work(conn());
    // Слоты артефактов — в пределах мира: правим строку текущего мира.
    exec_params(work, "UPDATE character_artifact ca SET slot_id = $3 "
                      "FROM character c "
                      "WHERE ca.character_id = $1 AND ca.artifact_id = $2 "
                      "AND c.id = ca.character_id "
                      "AND ca.world_id = c.world_id",
                characterId, artifactId, slotId);
    work.commit();
}

void CharacterDao::unequipArtifact(int characterId, int artifactId) {
    pqxx::work work(conn());
    exec_params(work, "UPDATE character_artifact ca SET slot_id = NULL "
                      "FROM character c "
                      "WHERE ca.character_id = $1 AND ca.artifact_id = $2 "
                      "AND c.id = ca.character_id "
                      "AND ca.world_id = c.world_id",
                characterId, artifactId);
    work.commit();
}

void CharacterDao::addHorse(int characterId, int horseId) {
    pqxx::work work(conn());
    exec_params(work, "INSERT INTO character_horse (character_id, horse_id, "
                     "world_id) "
                     "SELECT $1, $2, world_id FROM character WHERE id = $1 "
                     "ON CONFLICT DO NOTHING",
                     characterId, horseId);
    work.commit();
}

void CharacterDao::removeHorse(int characterId, int horseId) {
    pqxx::work work(conn());
    exec_params(work, "DELETE FROM character_horse WHERE character_id = $1 AND "
                     "horse_id = $2",
                     characterId, horseId);
    work.commit();
}

void CharacterDao::equip(int characterId, int slotId, int itemInstanceId) {
    pqxx::work work(conn());
    // Мир слота — мир самого предмета: надеть вещь из другого мира нельзя
    // (её там нет). Слот уникален в пределах (персонаж, мир).
    exec_params(work, "INSERT INTO character_equipment (character_id, "
                     "world_id, equipment_slot_id, item_instance_id) "
                     "SELECT $1, i.world_id, $2, i.id FROM item_instance i "
                     "WHERE i.id = $3 AND i.world_id IS NOT NULL "
                     "ON CONFLICT (character_id, world_id, equipment_slot_id) "
                     "DO UPDATE SET item_instance_id = EXCLUDED.item_instance_id",
                     characterId, slotId, itemInstanceId);
    work.commit();
}

void CharacterDao::unequip(int characterId, int slotId) {
    pqxx::work work(conn());
    // Снятие — только из слота текущего мира персонажа.
    exec_params(work, "DELETE FROM character_equipment ce USING character c "
                     "WHERE ce.character_id = $1 "
                     "AND ce.equipment_slot_id = $2 "
                     "AND c.id = ce.character_id "
                     "AND ce.world_id = c.world_id",
                     characterId, slotId);
    work.commit();
}

std::vector<std::string> CharacterDao::freeNotes(int characterId,
                                                 int worldId) const {
    pqxx::nontransaction tx(conn());
    const pqxx::result rows = exec_params(tx,
        "SELECT note FROM character_free_item "
        "WHERE character_id = $1 AND world_id = $2 ORDER BY id",
        characterId, worldId);
    std::vector<std::string> out;
    out.reserve(rows.size());
    for (const auto& r : rows) out.push_back(r[0].as<std::string>());
    return out;
}

void CharacterDao::addFreeNote(int characterId, int worldId,
                               const std::string& note) {
    pqxx::work work(conn());
    exec_params(work,
        "INSERT INTO character_free_item (character_id, world_id, note) "
        "VALUES ($1, $2, $3)",
        characterId, worldId, note);
    work.commit();
}


}  // namespace repository