#include "dao/Catalog.hpp"

#include <optional>
#include <set>
#include <stdexcept>
#include <string>

namespace repository {

namespace {

// Белый список таблиц, допустимых в конкатенируемых запросах ниже: имя
// таблицы склеивается со строкой SQL, поэтому значение проверяется перед
// использованием (имена — справочные таблицы V1 «id + name»).
bool knownSimpleTable(const std::string& table) {
    static const std::set<std::string> kTables = {
        "world",         "rarity",         "element",
        "character_class", "skill_type",   "spell_type",
        "artifact_slot", "artifact_group", "equipment_slot",
        "equipment_type"};
    return kTables.count(table) != 0;
}

void requireKnownTable(const std::string& table) {
    if (!knownSimpleTable(table))
        throw std::invalid_argument(
            "Catalog: неизвестная таблица справочника: " + table);
}

// Читает необязательное целое из колонки (SQL NULL -> std::nullopt).
std::optional<int> opt_int(const pqxx::row& row, const char* col) {
    if (row[col].is_null()) return std::nullopt;
    return row[col].as<int>();
}

// Читает строку (NULL -> пустая строка).
std::string txt(const pqxx::row& row, const char* col) {
    if (row[col].is_null()) return {};
    return row[col].as<std::string>();
}

/// Один базовый паспорт «id + name» справочной таблицы.
template <typename T>
void load_simple(pqxx::work& work, const std::string& table,
                 std::vector<T>& out) {
    requireKnownTable(table);
    const pqxx::result rows = work.exec("SELECT id, name FROM " + table);
    out.reserve(out.size() + rows.size());
    for (const auto& r : rows)
        out.push_back(T{r["id"].as<int>(), txt(r, "name")});
}

// Паспорт таблицы со ссылкой на world_id на первом месте.
template <typename T>
void load_simple_world(pqxx::work& work, const std::string& table,
                       std::vector<T>& out) {
    requireKnownTable(table);
    const pqxx::result rows = work.exec("SELECT id, world_id, name FROM " + table);
    out.reserve(out.size() + rows.size());
    for (const auto& r : rows) {
        T t;
        t.id = r["id"].as<int>();
        t.worldId = r["world_id"].as<int>();
        t.name = txt(r, "name");
        out.push_back(std::move(t));
    }
}

}  // namespace

void Catalog::buildIndexes() {
    const auto idx = [](const auto& vec, auto& map) {
        map.clear();
        map.reserve(vec.size());
        for (size_t i = 0; i < vec.size(); ++i) map[vec[i].id] = i;
    };
    idx(worlds, worldIdx);
    idx(rarities, rarityIdx);
    idx(elements, elementIdx);
    idx(classes, classIdx);
    idx(skillTypes, skillTypeIdx);
    idx(spellTypes, spellTypeIdx);
    idx(artifactSlots, artifactSlotIdx);
    idx(artifactGroups, artifactGroupIdx);
    idx(equipmentSlots, equipmentSlotIdx);
    idx(equipmentTypes, equipmentTypeIdx);
    idx(fractions, fractionIdx);
    idx(creatures, creatureIdx);
    idx(horses, horseIdx);
    idx(artifacts, artifactIdx);
    idx(items, itemIdx);
    idx(stones, stoneIdx);
    idx(gems, gemIdx);
    idx(potions, potionIdx);
    idx(spells, spellIdx);
    idx(skills, skillIdx);
}

Catalog loadCatalog(pqxx::connection& conn) {
    Catalog cat;
    pqxx::work work(conn);

    // --- Базовые справочники ---
    load_simple(work, "world", cat.worlds);
    load_simple(work, "rarity", cat.rarities);
    load_simple(work, "element", cat.elements);
    load_simple(work, "character_class", cat.classes);
    load_simple(work, "skill_type", cat.skillTypes);
    load_simple(work, "spell_type", cat.spellTypes);
    load_simple(work, "artifact_slot", cat.artifactSlots);
    load_simple(work, "artifact_group", cat.artifactGroups);
    load_simple(work, "equipment_slot", cat.equipmentSlots);
    load_simple(work, "equipment_type", cat.equipmentTypes);

    // --- Игровые шаблоны ---

    {
        const pqxx::result rows = work.exec(
            "SELECT id, world_id, name, race, money, power, magic, tech, "
            "friendship, resources, place, capital, description FROM fraction");
        cat.fractions.reserve(rows.size());
        for (const auto& r : rows) {
            model::Fraction f;
            f.id = r["id"].as<int>();
            f.worldId = r["world_id"].as<int>();
            f.name = txt(r, "name");
            f.race = txt(r, "race");
            f.money = r["money"].as<int>();
            f.power = r["power"].as<int>();
            f.magic = r["magic"].as<int>();
            f.tech = r["tech"].as<int>();
            f.friendship = r["friendship"].as<int>();
            f.resources = r["resources"].as<int>();
            f.place = txt(r, "place");
            f.capital = txt(r, "capital");
            f.description = txt(r, "description");
            cat.fractions.push_back(std::move(f));
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT id, world_id, name, level, drop_text, description "
            "FROM creature");
        cat.creatures.reserve(rows.size());
        for (const auto& r : rows) {
            model::Creature c;
            c.id = r["id"].as<int>();
            c.worldId = r["world_id"].as<int>();
            c.name = txt(r, "name");
            c.level = r["level"].as<int>();
            c.dropText = txt(r, "drop_text");
            c.description = txt(r, "description");
            cat.creatures.push_back(std::move(c));
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT id, world_id, name, cost, cost_status, rarity_id, "
            "description FROM horse");
        cat.horses.reserve(rows.size());
        for (const auto& r : rows) {
            model::Horse h;
            h.id = r["id"].as<int>();
            h.worldId = r["world_id"].as<int>();
            h.name = txt(r, "name");
            h.cost = opt_int(r, "cost");
            h.costStatus = txt(r, "cost_status");
            h.rarityId = r["rarity_id"].as<int>();
            h.description = txt(r, "description");
            cat.horses.push_back(std::move(h));
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT id, source_world_id, name, slot_id, rarity_id, group_id, "
            "description FROM artifact");
        cat.artifacts.reserve(rows.size());
        for (const auto& r : rows) {
            model::Artifact a;
            a.id = r["id"].as<int>();
            a.sourceWorldId = r["source_world_id"].as<int>();
            a.name = txt(r, "name");
            a.slotId = r["slot_id"].as<int>();
            a.rarityId = opt_int(r, "rarity_id");
            a.groupId = opt_int(r, "group_id");
            a.description = txt(r, "description");
            cat.artifacts.push_back(std::move(a));
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT id, world_id, name, cost, cost_status, rarity_id, "
            "equipment_type_id, description FROM item_template");
        cat.items.reserve(rows.size());
        for (const auto& r : rows) {
            model::ItemTemplate i;
            i.id = r["id"].as<int>();
            i.worldId = r["world_id"].as<int>();
            i.name = txt(r, "name");
            i.cost = opt_int(r, "cost");
            i.costStatus = txt(r, "cost_status");
            i.rarityId = r["rarity_id"].as<int>();
            i.equipmentTypeId = opt_int(r, "equipment_type_id");
            i.description = txt(r, "description");
            cat.items.push_back(std::move(i));
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT id, name, rarity_id, description FROM stone");
        cat.stones.reserve(rows.size());
        for (const auto& r : rows) {
            model::Stone s;
            s.id = r["id"].as<int>();
            s.name = txt(r, "name");
            s.rarityId = r["rarity_id"].as<int>();
            s.description = txt(r, "description");
            cat.stones.push_back(std::move(s));
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT id, name, rarity_id, description FROM gem");
        cat.gems.reserve(rows.size());
        for (const auto& r : rows) {
            model::Gem g;
            g.id = r["id"].as<int>();
            g.name = txt(r, "name");
            g.rarityId = r["rarity_id"].as<int>();
            g.description = txt(r, "description");
            cat.gems.push_back(std::move(g));
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT id, world_id, name, count, recipy, description FROM potion");
        cat.potions.reserve(rows.size());
        for (const auto& r : rows) {
            model::Potion p;
            p.id = r["id"].as<int>();
            p.worldId = r["world_id"].as<int>();
            p.name = txt(r, "name");
            p.count = r["count"].as<int>();
            p.recipy = txt(r, "recipy");
            p.description = txt(r, "description");
            cat.potions.push_back(std::move(p));
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT id, world_id, name, spell_type_id, level, description "
            "FROM spell");
        cat.spells.reserve(rows.size());
        for (const auto& r : rows) {
            model::Spell s;
            s.id = r["id"].as<int>();
            s.worldId = r["world_id"].as<int>();
            s.name = txt(r, "name");
            s.spellTypeId = r["spell_type_id"].as<int>();
            s.level = r["level"].as<int>();
            s.description = txt(r, "description");
            cat.spells.push_back(std::move(s));
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT id, world_id, name, class_id, type_id, legendarium_cost, "
            "category, step, description FROM skill");
        cat.skills.reserve(rows.size());
        for (const auto& r : rows) {
            model::Skill s;
            s.id = r["id"].as<int>();
            s.worldId = r["world_id"].as<int>();
            s.name = txt(r, "name");
            s.classId = opt_int(r, "class_id");
            s.typeId = r["type_id"].as<int>();
            s.legendariumCost = opt_int(r, "legendarium_cost");
            s.category = opt_int(r, "category");
            s.step = opt_int(r, "step");
            s.description = txt(r, "description");
            cat.skills.push_back(std::move(s));
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT id, world_id, skill_group, category, step, price "
            "FROM training_price");
        cat.trainingPrices.reserve(rows.size());
        for (const auto& r : rows) {
            model::TrainingPrice t;
            t.id = r["id"].as<int>();
            t.worldId = r["world_id"].as<int>();
            t.skillGroup = txt(r, "skill_group");
            t.category = r["category"].as<int>();
            t.step = r["step"].as<int>();
            t.price = r["price"].as<int>();
            cat.trainingPrices.push_back(std::move(t));
        }
    }

    // --- Индексы нужны для раскрытия связей m:n. ---
    cat.buildIndexes();

    // --- Связи m:n ---

    {
        const pqxx::result rows = work.exec(
            "SELECT creature_id, fraction_id FROM creature_habitation");
        for (const auto& r : rows) {
            if (auto* c = byId(cat.creatures, cat.creatureIdx,
                               r["creature_id"].as<int>()))
                c->fractionIds.push_back(r["fraction_id"].as<int>());
        }
    }

    {
        const pqxx::result rows =
            work.exec("SELECT horse_id, element_id FROM horse_element");
        for (const auto& r : rows) {
            if (auto* h = byId(cat.horses, cat.horseIdx,
                               r["horse_id"].as<int>()))
                h->elementIds.push_back(r["element_id"].as<int>());
        }
    }

    {
        const pqxx::result rows =
            work.exec("SELECT world_id, artifact_id FROM world_artifact");
        for (const auto& r : rows) {
            if (auto* a = byId(cat.artifacts, cat.artifactIdx,
                               r["artifact_id"].as<int>()))
                a->worldIds.push_back(r["world_id"].as<int>());
        }
    }

    {
        const pqxx::result rows =
            work.exec("SELECT item_id, element_id FROM item_element");
        for (const auto& r : rows) {
            if (auto* i = byId(cat.items, cat.itemIdx, r["item_id"].as<int>()))
                i->elementIds.push_back(r["element_id"].as<int>());
        }
    }

    {
        const pqxx::result rows =
            work.exec("SELECT item_id, fraction_id FROM item_fraction");
        for (const auto& r : rows) {
            if (auto* i = byId(cat.items, cat.itemIdx, r["item_id"].as<int>()))
                i->fractionIds.push_back(r["fraction_id"].as<int>());
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT item_id, stone_id, count_required FROM item_stone");
        for (const auto& r : rows) {
            if (auto* i = byId(cat.items, cat.itemIdx, r["item_id"].as<int>()))
                i->requiredStones[r["stone_id"].as<int>()] =
                    r["count_required"].as<int>();
        }
    }

    {
        const pqxx::result rows =
            work.exec("SELECT spell_id, element_id FROM spell_element");
        for (const auto& r : rows) {
            if (auto* s = byId(cat.spells, cat.spellIdx,
                               r["spell_id"].as<int>()))
                s->elementIds.push_back(r["element_id"].as<int>());
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT skill_id, required_skill_id FROM skill_requirement");
        for (const auto& r : rows) {
            if (auto* s = byId(cat.skills, cat.skillIdx,
                               r["skill_id"].as<int>()))
                s->requiredSkillIds.push_back(r["required_skill_id"].as<int>());
        }
    }

    {
        const pqxx::result rows = work.exec(
            "SELECT skill_id, requirement FROM custom_skill_requirement");
        for (const auto& r : rows) {
            if (auto* s = byId(cat.skills, cat.skillIdx,
                               r["skill_id"].as<int>()))
                s->customRequirements.push_back(txt(r, "requirement"));
        }
    }

    work.commit();
    return cat;
}

}  // namespace repository