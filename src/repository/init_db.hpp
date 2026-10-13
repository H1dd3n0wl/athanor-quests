#pragma once

#include <pqxx/pqxx>
#include <string>

/// Открывает соединение, превращая pqxx-ошибки в понятный runtime_error
/// (недоступная БД, неверный DSN) с подсказкой про ATHANOR_PG_DSN.
/// Вызывается из demo_main.cpp и bot::BotApp (src/main.cpp открывает
/// bot::BotApp) — там верхний catch печатает текст и завершает процесс
/// с кодом 1.
pqxx::connection connect_or_throw(const std::string& dsn);

/// Выполняет SQL-файл целиком одним exec() в одной транзакции; по конвенции
/// файлы миграций содержат только DDL, данные загружаются отдельно
/// (load_prepared_data).
void apply_migration(pqxx::connection& conn, const std::string& filepath);

/// Проверяет, что текущий каталог — build/src: относительные пути
/// seed/prepared_data внутри tables_config.json резолвятся от CWD, иначе
/// загрузчик или парсер упали бы с ошибкой «файл не найден». Бросает
/// std::runtime_error с подсказкой о правильном каталоге запуска.
/// Вызывается в demo и prepare до первой работы с CSV.
void requireDataLayout();

/// Загружает подготовленные CSV-файлы (database/prepared_data/) в таблицы БД.
/// Маппинг «таблица -> (path, columns)» берётся из tables_config.json.
void load_prepared_data(pqxx::connection& conn, const std::string& config_path);