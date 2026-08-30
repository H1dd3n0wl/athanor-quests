#pragma once

#include <pqxx/pqxx>
#include <string>

void prepare_data();
void apply_migration(pqxx::connection& conn, const std::string& filepath);