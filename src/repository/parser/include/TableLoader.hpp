#pragma once

#include "TableContainer.hpp"
#include "nlohmann/json.hpp"

class TableLoader {
public:
    TableLoader(const std::string& json_filename);

    std::shared_ptr<CsvTable> get_table(const std::string& table_name);

private:
    void init_table_container();
    void load_tables();
    std::vector<tableConfig> parse_table_config();
    void load_json();

    nlohmann::json tables_cfg_;
    std::string json_filename_;
    std::unordered_map<std::string, std::shared_ptr<CsvTable>> table_pointers_;

    TableContainer instance_;
};