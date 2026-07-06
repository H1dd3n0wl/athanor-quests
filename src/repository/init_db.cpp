#include "csv_parser.hpp"
#include "registry.hpp"
#include <filesystem>
#include <fstream>
#include <pqxx/pqxx>
#include <sstream>

namespace fs = std::filesystem;

void prepare_data() {
    ParserRegistry registry = createRegistry();

    ParserConfig athanor_config;
    athanor_config.base_path = "../../database/seed_data/athanor_entries/";
    ParserConfig pseudonor_config;
    pseudonor_config.base_path = "../../database/seed_data/pseudonor_entries/";

    std::string result_path = "../../database/prepared_data/";

    std::vector<std::string> athanor_entries = {
        "artifact", "creature", "fraction", "horse",
        "item",     "potion",   "skill",    "spell"};

    std::vector<std::string> pseudonor_entries = {
        "artifact", "fraction", "horse", "item", "skill", "spell", "stone"};

    std::string item = "artifact";
    std::string entrie = "pseudonor_" + item;
    std::string init_file = item + "s.csv";
    std::string result_file = result_path + entrie + "s.csv";
    if (!fs::exists(result_file)) {
        auto pseudonor_artifact_handler = registry.create(entrie);
        CsvParser pseudonor_artifact_parser(pseudonor_config, init_file,
                                            pseudonor_artifact_handler);
        pseudonor_artifact_parser.parse();
    }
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