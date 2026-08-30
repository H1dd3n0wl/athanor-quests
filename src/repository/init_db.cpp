#include "ParserRegistry.hpp"

#include "init_db.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <pqxx/pqxx>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

void prepare_data() {
    ParserRegistry registry;
    registry.parse_all();
}

void apply_migration(pqxx::connection& conn, const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open migration file: " + filepath);
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string sql = buffer.str();

    pqxx::work w(conn);
    w.exec(sql);
    w.commit();
}