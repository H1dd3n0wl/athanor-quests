#include "ParserRegistry.hpp"

#include "init_db.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <pqxx/pqxx>
#include <sstream>

namespace fs = std::filesystem;

void prepare_data() {
    ParserRegistry registry;
    registry.parse_all();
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