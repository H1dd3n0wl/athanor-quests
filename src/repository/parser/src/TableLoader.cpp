#include "TableLoader.hpp"

#include <fstream>
#include <stdexcept>

TableLoader::TableLoader(const std::string& json_filename)
    : json_filename_(json_filename) {
    load_json();
    init_table_container();
    load_tables();
}

std::shared_ptr<CsvTable>
TableLoader::get_table(const std::string& table_name) {
    std::lock_guard<std::mutex> lock(mtx_);

    auto it = cache_.find(table_name);
    if (it != cache_.end()) {
        return it->second;
    }

    auto builderIt = builders_.find(table_name);
    if (builderIt == builders_.end()) {
        throw std::runtime_error("illegal table name: " + table_name);
    }

    auto table = builderIt->second(); // создаём только сейчас
    cache_[table_name] = table;
    return table;
}

void TableLoader::save_all() {
    std::lock_guard<std::mutex> lock(mtx_);
    for (const auto& [name, table] : cache_) {
        table->save();
    }
}

void TableLoader::init_table_container() {
    auto all_tables_configs = parse_table_config();
    for (const auto& cfg : all_tables_configs) {
        builders_[cfg.table_name] = [cfg]() {
            return std::make_shared<CsvTable>(cfg);
        };
        if (cfg.generated) {
            generated_tables_.insert(cfg.table_name);
        }
    }
}

void TableLoader::load_tables() {
    // Таблицы создаются здесь сразу, а не лениво по первому get_table:
    // seed-таблицы должны быть прочитаны до запуска парсеров, а
    // generated — очищены до первого чтения их содержимого парсерами.
    for (const auto& [name, _] : builders_) {
        auto table = get_table(name);
        if (generated_tables_.contains(name)) {
            table->clear();
        }
    }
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
        tc.generated = cfg.value("generated", false);

        if (cfg.contains("columns") && cfg["columns"].is_array()) {
            tc.columns = cfg["columns"].get<std::vector<std::string>>();
        }
        result.push_back(tc);
    }
    return result;
}

void TableLoader::load_json() {
    std::ifstream file(json_filename_);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open tables config: " +
                                 json_filename_);
    }
    file >> tables_cfg_;
    if (!file) {
        throw std::runtime_error("Failed to parse tables config: " +
                                 json_filename_);
    }
}