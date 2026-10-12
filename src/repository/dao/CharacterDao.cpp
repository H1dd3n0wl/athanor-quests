#include "dao/CharacterDao.hpp"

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

CharacterDao::CharacterDao(pqxx::connection& conn) : conn_(conn) {}

int CharacterDao::findOrCreatePlayer(int64_t telegramId,
                                     const std::string& displayName) {
    pqxx::work work(conn_);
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
    pqxx::nontransaction tx(conn_);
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
    pqxx::work work(conn_);
    // Пустой optional -> SQL NULL (pqxx конвертирует сам).
    exec_params(work, "UPDATE player SET active_character_id = $2 "
                     "WHERE id = $1",
                     playerId, characterId);
    work.commit();
}

int CharacterDao::createCharacter(const model::Character& chr) {
    pqxx::work work(conn_);
    const pqxx::result created = exec_params(work, 
        "INSERT INTO character (player_id, world_id, fraction_id, class_id, "
        "name, level, exp, money_pp, money_cc, legendarium_amount, mana, "
        "description) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, "
        "$12) RETURNING id",
        chr.playerId, chr.worldId,
        chr.fractionId,  // пустой optional -> SQL NULL
        chr.classId,     // у новых персонажей задан (см. CharacterService)
        chr.name, chr.level, chr.exp, chr.moneyPp, chr.moneyCc,
        chr.legendariumAmount, chr.mana, chr.description);
    const int id = created[0][0].as<int>();
    work.commit();
    return id;
}

std::optional<model::Character>
CharacterDao::getCharacter(int id) const {
    pqxx::nontransaction tx(conn_);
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
    pqxx::nontransaction tx(conn_);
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
    pqxx::work work(conn_);
    exec_params(work, "UPDATE character SET world_id = $2, fraction_id = $3 "
                     "WHERE id = $1",
                     id, worldId,
                     fractionId);  // пустой optional -> SQL NULL
    work.commit();
}

void CharacterDao::updateCharacter(const model::Character& chr) {
    pqxx::work work(conn_);
    exec_params(work, "UPDATE character SET level = $2, exp = $3, "
                     "money_pp = $4, money_cc = $5, "
                     "legendarium_amount = $6, mana = $7 WHERE id = $1",
                     chr.id, chr.level, chr.exp, chr.moneyPp, chr.moneyCc,
                     chr.legendariumAmount, chr.mana);
    work.commit();
}

void CharacterDao::addBranchPoints(int characterId, int classId, int delta) {
    pqxx::work work(conn_);
    exec_params(work, "INSERT INTO character_branch_points "
                     "(character_id, class_id, spent) VALUES ($1, $2, $3) "
                     "ON CONFLICT (character_id, class_id) "
                     "DO UPDATE SET spent = character_branch_points.spent "
                     "              + EXCLUDED.spent",
                     characterId, classId, delta);
    work.commit();
}

std::vector<std::pair<int, int>>
CharacterDao::branchPointsOf(int characterId) const {
    pqxx::nontransaction tx(conn_);
    const pqxx::result rows = exec_params(tx, 
        "SELECT class_id, spent FROM character_branch_points "
        "WHERE character_id = $1 ORDER BY class_id",
        characterId);
    std::vector<std::pair<int, int>> out;
    out.reserve(rows.size());
    for (const auto& r : rows)
        out.emplace_back(r[0].as<int>(), r[1].as<int>());
    return out;
}

void CharacterDao::removeCharacter(int id) {
    pqxx::work work(conn_);
    exec_params(work, "DELETE FROM character WHERE id = $1", id);
    work.commit();
}

int CharacterDao::addItemInstance(int ownerId, int templateId) {
    pqxx::work work(conn_);
    const pqxx::result created = exec_params(work, 
        "INSERT INTO item_instance (template_id, owner_id) VALUES ($1, $2) "
        "RETURNING id",
        templateId, ownerId);
    const int id = created[0][0].as<int>();
    work.commit();
    return id;
}

std::vector<model::ItemInstance> CharacterDao::itemsOf(int ownerId) const {
    pqxx::nontransaction tx(conn_);
    const pqxx::result rows = exec_params(tx, 
        "SELECT id, template_id, owner_id, durability FROM item_instance "
        "WHERE owner_id = $1 ORDER BY id",
        ownerId);
    std::vector<model::ItemInstance> out;
    out.reserve(rows.size());
    for (const auto& r : rows) {
        model::ItemInstance item;
        item.id = r["id"].as<int>();
        item.templateId = r["template_id"].as<int>();
        item.ownerId = ownerId;
        if (!r["durability"].is_null())
            item.durability = r["durability"].as<int>();
        out.push_back(std::move(item));
    }
    return out;
}

void CharacterDao::removeItemInstance(int instanceId) {
    pqxx::work work(conn_);
    exec_params(work, "DELETE FROM item_instance WHERE id = $1", instanceId);
    work.commit();
}

bool CharacterDao::hasSkill(int characterId, int skillId) const {
    pqxx::nontransaction tx(conn_);
    const pqxx::result rows = exec_params(tx, 
        "SELECT 1 FROM character_skill WHERE character_id = $1 AND skill_id = "
        "$2",
        characterId, skillId);
    return !rows.empty();
}

void CharacterDao::learnSkill(int characterId, int skillId) {
    pqxx::work work(conn_);
    exec_params(work, "INSERT INTO character_skill (character_id, skill_id) "
                     "VALUES ($1, $2) ON CONFLICT DO NOTHING",
                     characterId, skillId);
    work.commit();
}

void CharacterDao::forgetSkill(int characterId, int skillId) {
    pqxx::work work(conn_);
    exec_params(work, "DELETE FROM character_skill WHERE character_id = $1 AND "
                     "skill_id = $2",
                     characterId, skillId);
    work.commit();
}

std::vector<int> CharacterDao::skillsOf(int characterId) const {
    pqxx::nontransaction tx(conn_);
    const pqxx::result rows = exec_params(tx, 
        "SELECT skill_id FROM character_skill WHERE character_id = $1 "
        "ORDER BY skill_id",
        characterId);
    std::vector<int> out;
    out.reserve(rows.size());
    for (const auto& r : rows) out.push_back(r[0].as<int>());
    return out;
}

bool CharacterDao::hasSpell(int characterId, int spellId) const {
    pqxx::nontransaction tx(conn_);
    const pqxx::result rows = exec_params(tx, 
        "SELECT 1 FROM character_spell WHERE character_id = $1 AND spell_id = "
        "$2",
        characterId, spellId);
    return !rows.empty();
}

void CharacterDao::learnSpell(int characterId, int spellId) {
    pqxx::work work(conn_);
    exec_params(work, "INSERT INTO character_spell (character_id, spell_id) "
                     "VALUES ($1, $2) ON CONFLICT DO NOTHING",
                     characterId, spellId);
    work.commit();
}

void CharacterDao::forgetSpell(int characterId, int spellId) {
    pqxx::work work(conn_);
    exec_params(work, "DELETE FROM character_spell WHERE character_id = $1 AND "
                     "spell_id = $2",
                     characterId, spellId);
    work.commit();
}

std::vector<int> CharacterDao::spellsOf(int characterId) const {
    pqxx::nontransaction tx(conn_);
    const pqxx::result rows = exec_params(tx, 
        "SELECT spell_id FROM character_spell WHERE character_id = $1 "
        "ORDER BY spell_id",
        characterId);
    std::vector<int> out;
    out.reserve(rows.size());
    for (const auto& r : rows) out.push_back(r[0].as<int>());
    return out;
}

void CharacterDao::addArtifact(int characterId, int artifactId) {
    pqxx::work work(conn_);
    exec_params(work, "INSERT INTO character_artifact (character_id, "
                     "artifact_id) VALUES ($1, $2) ON CONFLICT DO NOTHING",
                     characterId, artifactId);
    work.commit();
}

void CharacterDao::removeArtifact(int characterId, int artifactId) {
    pqxx::work work(conn_);
    exec_params(work, "DELETE FROM character_artifact WHERE character_id = $1 "
                     "AND artifact_id = $2",
                     characterId, artifactId);
    work.commit();
}

std::vector<int> CharacterDao::artifactsOf(int characterId) const {
    pqxx::nontransaction tx(conn_);
    const pqxx::result rows = exec_params(tx, 
        "SELECT artifact_id FROM character_artifact WHERE character_id = $1 "
        "ORDER BY artifact_id",
        characterId);
    std::vector<int> out;
    out.reserve(rows.size());
    for (const auto& r : rows) out.push_back(r[0].as<int>());
    return out;
}

std::vector<std::pair<int, int>>
CharacterDao::artifactSlotsOf(int characterId) const {
    pqxx::nontransaction tx(conn_);
    const pqxx::result rows = exec_params(tx,
        "SELECT slot_id, artifact_id FROM character_artifact "
        "WHERE character_id = $1 AND slot_id IS NOT NULL ORDER BY slot_id",
        characterId);
    std::vector<std::pair<int, int>> out;
    out.reserve(rows.size());
    for (const auto& r : rows)
        out.emplace_back(r[0].as<int>(), r[1].as<int>());
    return out;
}

void CharacterDao::equipArtifact(int characterId, int artifactId,
                                 int slotId) {
    pqxx::work work(conn_);
    exec_params(work, "UPDATE character_artifact SET slot_id = $3 "
                      "WHERE character_id = $1 AND artifact_id = $2",
                characterId, artifactId, slotId);
    work.commit();
}

void CharacterDao::unequipArtifact(int characterId, int artifactId) {
    pqxx::work work(conn_);
    exec_params(work, "UPDATE character_artifact SET slot_id = NULL "
                      "WHERE character_id = $1 AND artifact_id = $2",
                characterId, artifactId);
    work.commit();
}

void CharacterDao::addHorse(int characterId, int horseId) {
    pqxx::work work(conn_);
    exec_params(work, "INSERT INTO character_horse (character_id, horse_id) "
                     "VALUES ($1, $2) ON CONFLICT DO NOTHING",
                     characterId, horseId);
    work.commit();
}

void CharacterDao::removeHorse(int characterId, int horseId) {
    pqxx::work work(conn_);
    exec_params(work, "DELETE FROM character_horse WHERE character_id = $1 AND "
                     "horse_id = $2",
                     characterId, horseId);
    work.commit();
}

std::vector<int> CharacterDao::horsesOf(int characterId) const {
    pqxx::nontransaction tx(conn_);
    const pqxx::result rows = exec_params(tx, 
        "SELECT horse_id FROM character_horse WHERE character_id = $1 "
        "ORDER BY horse_id",
        characterId);
    std::vector<int> out;
    out.reserve(rows.size());
    for (const auto& r : rows) out.push_back(r[0].as<int>());
    return out;
}

void CharacterDao::equip(int characterId, int slotId, int itemInstanceId) {
    pqxx::work work(conn_);
    exec_params(work, "INSERT INTO character_equipment (character_id, "
                     "equipment_slot_id, item_instance_id) VALUES ($1, $2, "
                     "$3) ON CONFLICT (character_id, equipment_slot_id) DO "
                     "UPDATE SET item_instance_id = EXCLUDED.item_instance_id",
                     characterId, slotId, itemInstanceId);
    work.commit();
}

void CharacterDao::unequip(int characterId, int slotId) {
    pqxx::work work(conn_);
    exec_params(work, "DELETE FROM character_equipment WHERE character_id = $1 "
                     "AND equipment_slot_id = $2",
                     characterId, slotId);
    work.commit();
}

std::vector<std::pair<int, int>>
CharacterDao::equipmentOf(int characterId) const {
    pqxx::nontransaction tx(conn_);
    const pqxx::result rows = exec_params(tx, 
        "SELECT equipment_slot_id, item_instance_id FROM character_equipment "
        "WHERE character_id = $1 ORDER BY equipment_slot_id",
        characterId);
    std::vector<std::pair<int, int>> out;
    out.reserve(rows.size());
    for (const auto& r : rows)
        out.emplace_back(r[0].as<int>(), r[1].as<int>());
    return out;
}

}  // namespace repository