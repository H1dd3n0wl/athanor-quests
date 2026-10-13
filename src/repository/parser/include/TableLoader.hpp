#pragma once

#include "CsvTable.hpp"
#include "nlohmann/json.hpp"

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Реестр CSV-таблиц по tables_config.json: ленивые билдеры и кэш готовых
// таблиц (доступ под мьютексом). В конструкторе все таблицы создаются, а
// помеченные generated — очищаются; save_all() записывает на диск
// изменённые таблицы одним проходом.
class TableLoader {
public:
    TableLoader(const std::string& json_filename);

    std::shared_ptr<CsvTable> get_table(const std::string& table_name);
    // Записывает на диск все изменённые таблицы одним проходом в конце.
    void save_all();

private:
    void init_table_container();
    void load_tables();
    std::vector<tableConfig> parse_table_config();
    void load_json();

    nlohmann::json tables_cfg_;
    std::string json_filename_;
    std::unordered_map<std::string, std::function<std::shared_ptr<CsvTable>()>>
        builders_;
    std::unordered_map<std::string, std::shared_ptr<CsvTable>> cache_;
    std::unordered_set<std::string> generated_tables_;
    std::mutex mtx_;
};