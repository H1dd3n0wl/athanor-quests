#include "TableLoader.hpp"

TableLoader::TableLoader(const std::string& json_filename)
    : json_filename_(json_filename) {
    load_json();
    init_table_container();
    load_tables();
}

std::shared_ptr<CsvTable>
TableLoader::get_table(const std::string& table_name) {
    if (table_pointers_.contains(table_name)) {
        return table_pointers_[table_name];
    } else {
        throw std::runtime_error("illegal table name: " + table_name);
        return nullptr;
    }
}

void TableLoader::init_table_container() {
    auto all_tables_configs = parse_table_config();
    for (const auto& cfg : all_tables_configs) {
        instance_.registerTable(cfg.table_name, [cfg]() {
            return std::make_shared<CsvTable>(cfg);
        });
    }
}

void TableLoader::load_tables() {
    table_pointers_["world"] = instance_.getTable("world");
    table_pointers_["rarity"] = instance_.getTable("rarity");
    table_pointers_["element"] = instance_.getTable("element");
    table_pointers_["artifact_slot"] = instance_.getTable("artifact_slot");
    table_pointers_["equipment_slot"] = instance_.getTable("equipment_slot");
    table_pointers_["equipment_type"] = instance_.getTable("equipment_type");
    table_pointers_["character_class"] = instance_.getTable("character_class");
    table_pointers_["skill_type"] = instance_.getTable("skill_type");
    table_pointers_["spell_type"] = instance_.getTable("spell_type");
    table_pointers_["artifact_group"] = instance_.getTable("artifact_group");
    table_pointers_["fraction"] = instance_.getTable("fraction");
    table_pointers_["creature"] = instance_.getTable("creature");
    table_pointers_["creature_habitations"] =
        instance_.getTable("creature_habitations");
    table_pointers_["horse"] = instance_.getTable("horse");
    table_pointers_["horse_element"] = instance_.getTable("horse_element");
    table_pointers_["artifact"] = instance_.getTable("artifact");
    table_pointers_["world_artifact"] = instance_.getTable("world_artifact");
    table_pointers_["item_template"] = instance_.getTable("item_template");
    table_pointers_["item_element"] = instance_.getTable("item_element");
    table_pointers_["item_fraction"] = instance_.getTable("item_fraction");
    table_pointers_["stone"] = instance_.getTable("stone");
    table_pointers_["item_stone"] = instance_.getTable("item_stone");
    table_pointers_["gem"] = instance_.getTable("gem");
    table_pointers_["spell"] = instance_.getTable("spell");
    table_pointers_["spell_element"] = instance_.getTable("spell_element");
    table_pointers_["skill"] = instance_.getTable("skill");
    table_pointers_["skill_requirement"] =
        instance_.getTable("skill_requirement");
    table_pointers_["custom_skill_requirement"] =
        instance_.getTable("custom_skill_requirement");
    table_pointers_["athanor_artifacts"] =
        instance_.getTable("athanor_artifacts");
    table_pointers_["athanor_creatures"] =
        instance_.getTable("athanor_creatures");
    table_pointers_["athanor_fractions"] =
        instance_.getTable("athanor_fractions");
    table_pointers_["athanor_horses"] = instance_.getTable("athanor_horses");
    table_pointers_["athanor_items"] = instance_.getTable("athanor_items");
    table_pointers_["athanor_potions"] = instance_.getTable("athanor_potions");
    table_pointers_["athanor_skills"] = instance_.getTable("athanor_skills");
    table_pointers_["athanor_spells"] = instance_.getTable("athanor_spells");
    table_pointers_["pseudonor_artifacts"] =
        instance_.getTable("pseudonor_artifacts");
    table_pointers_["pseudonor_fractions"] =
        instance_.getTable("pseudonor_fractions");
    table_pointers_["pseudonor_horses"] =
        instance_.getTable("pseudonor_horses");
    table_pointers_["pseudonor_items"] = instance_.getTable("pseudonor_items");
    table_pointers_["pseudonor_skills"] =
        instance_.getTable("pseudonor_skills");
    table_pointers_["pseudonor_spells"] =
        instance_.getTable("pseudonor_spells");
    table_pointers_["pseudonor_stones"] =
        instance_.getTable("pseudonor_stones");
}

std::vector<tableConfig> TableLoader::parse_table_config() {
    std::vector<tableConfig> result;
    const auto& configs = tables_cfg_["tables_configs"];
    for (auto it = configs.begin(); it != configs.end(); ++it) {
        tableConfig tc;
        tc.table_name = it.key();
        const auto& cfg = it.value();

        tc.filepath = cfg.value("path", "");
        std::string delim = cfg.value("delimiter", ",");
        tc.delimiter = delim.empty() ? ',' : delim[0];

        if (cfg.contains("columns") && cfg["columns"].is_array()) {
            tc.columns = cfg["columns"].get<std::vector<std::string>>();
        }
        result.push_back(tc);
    }
    return result;
}

void TableLoader::load_json() {
    std::ifstream file(json_filename_);
    file >> tables_cfg_;
}
