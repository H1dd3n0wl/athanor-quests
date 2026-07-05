#include "csv_parser.hpp"
#include "registry.hpp"
#include <fstream>
#include <pqxx/pqxx>
#include <sstream>

void prepare_data() {
    ParserRegistry registry = createRegistry();

    ParserConfig athanor_config;
    athanor_config.base_path = "../../database/seed_data/athanor_entries/";
    ParserConfig pseudonor_config;
    pseudonor_config.base_path = "../../database/seed_data/pseudonor_entries/";

    auto athanor_artifact_handler = registry.create("athanor_artifact");
    CsvParser athanor_artifact_parser(athanor_config, "artifacts.csv",
                                      athanor_artifact_handler);
    athanor_artifact_parser.parse();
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