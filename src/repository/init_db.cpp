#include "parser/include/handlers/AthanorHorseParser.hpp"
#include "parser/include/CsvTable.hpp"
#include "parser/include/TableContainer.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <pqxx/pqxx>
#include <sstream>

namespace fs = std::filesystem;

void init_table_container(TableContainer& container) {

    std::string result_path = "../../database/prepared_data/";
    std::string athanor_entrie = "../../database/seed_data/athanor_entries/";
    std::string pseudonor_entrie =
        "../../database/seed_data/pseudonor_entries/";

    std::vector<std::string> default_columns = {"id", "name"};

    std::vector<tableConfig> all_tables_cfgs = {
        {"world", result_path, ',', default_columns},
        {"rarity", result_path, ',', default_columns},
        {"element", result_path, ',', default_columns},
        {"artifact_slot", result_path, ',', default_columns},
        {"equipment_slot", result_path, ',', default_columns},
        {"equipment_type", result_path, ',', default_columns},
        {"character_class", result_path, ',', default_columns},
        {"skill_type", result_path, ',', default_columns},
        {"spell_type", result_path, ',', default_columns},
        {"artifact_group", result_path, ',', {"id", "world_id", "name"}},
        {"fraction",
         result_path,
         ',',
         {"id", "world_id", "name", "race", "money", "power", "magic", "tech",
          "friendship", "resources", "place", "capital", "description"}},
        {"creature",
         result_path,
         ',',
         {"id", "world_id", "name", "level", "drop_text", "description"}},
        {"creature_habitations",
         result_path,
         ',',
         {"creature_id", "fraction_id"}},
        {"horse",
         result_path,
         ',',
         {"id", "world_id", "name", "cost", "cost_status", "rarity_id",
          "description"}},
        {"horse_element", result_path, ',', {"horse_id", "element_id"}},
        {"artifact",
         result_path,
         ',',
         {"id", "source_world_id", "name", "slot_id", "rarity_id", "group_id",
          "description"}},
        {"world_artifact", result_path, ',', {"world_id", "artifact_id"}},
        {"item_template",
         result_path,
         ',',
         {"id", "world_id", "name", "cost", "rarity_id", "equipment_type_id",
          "description"}},
        {"item_element", result_path, ',', {"item_id", "element_id"}},
        {"item_fraction", result_path, ',', {"item_id", "fraction_id"}},
        {"pseudonor_stone",
         result_path,
         ',',
         {"id", "name", "rarity_id", "description"}},
        {"item_stone", result_path, ',', {"item_id", "stone_id"}},
        {"gem", result_path, ',', {"id", "name", "rarity_id", "description"}},
        {"spell",
         result_path,
         ',',
         {"id", "world_id", "name", "spell_type_id", "level", "description"}},
        {"spell_element", result_path, ',', {"spell_id", "element_id"}},
        {"skill",
         result_path,
         ',',
         {"id", "world_id", "name", "class_id", "type_id", "cost",
          "description"}},
        {"skill_requirement",
         result_path,
         ',',
         {"skill_id", "required_skill_id"}},
        {"custom_skill_requirement",
         result_path,
         ',',
         {"id", "skill_id", "requirement"}},
        {"horses",
         athanor_entrie,
         ';',
         {"name", "cost", "element", "rarity", "desc"}},
    };

    for (const auto& cfg : all_tables_cfgs) {
        container.registerTable(cfg.table_name, [cfg]() {
            return std::make_shared<CsvTable>(cfg);
        });
    }
}

void prepare_data() {
    TableContainer instance;
    init_table_container(instance);
    auto athanor_horses = instance.getTable("horses");
    auto result_horses = instance.getTable("horse");
    auto rarities = instance.getTable("rarity");
    auto horse_to_elements = instance.getTable("horse_element");
    auto elements = instance.getTable("element");
    auto horse_parser = std::make_unique<AthanorHorseParser>(
        athanor_horses, result_horses, rarities, horse_to_elements, elements);
    horse_parser->parse();
}

void apply_migration(pqxx::connection& conn, const std::string& filepath) {
    std::ifstream file(filepath);
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string sql = buffer.str();

    pqxx::work w(conn);
    w.exec(sql);
    w.commit();
}