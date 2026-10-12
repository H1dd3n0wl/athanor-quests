#pragma once

#include <pqxx/pqxx>
#include <string>

/// Выполняет SQL-файл миграции (только DDL) как один скрипт в транзакции.
void apply_migration(pqxx::connection& conn, const std::string& filepath);

/// Загружает подготовленные CSV-файлы (database/prepared_data/) в таблицы БД.
/// Маппинг «таблица -> (path, columns)» берётся из tables_config.json.
void load_prepared_data(pqxx::connection& conn, const std::string& config_path);