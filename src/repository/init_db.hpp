#pragma once

#include <pqxx/pqxx>
#include <string>

/// Открывает соединение, превращая pqxx-ошибки в понятный runtime_error
/// (недоступная БД, неверный DSN) с подсказкой про ATHANOR_PG_DSN.
/// Вызывается из main/demo — там верхний catch печатает текст и завершает
/// процесс с кодом 1.
pqxx::connection connect_or_throw(const std::string& dsn);

/// Выполняет SQL-файл миграции (только DDL) как один скрипт в транзакции.
void apply_migration(pqxx::connection& conn, const std::string& filepath);

/// Загружает подготовленные CSV-файлы (database/prepared_data/) в таблицы БД.
/// Маппинг «таблица -> (path, columns)» берётся из tables_config.json.
void load_prepared_data(pqxx::connection& conn, const std::string& config_path);