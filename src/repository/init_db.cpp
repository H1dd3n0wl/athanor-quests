// Путь к tables_config.json (ATHANOR_CONFIG_PATH) приходит в load_prepared_data()
// аргументом. Слой парсеров (ParserRegistry) в загрузке prepared-данных не
// участвует: он только формирует файлы database/prepared_data/ (бинарник
// prepare), которые хранятся в репозитории.

#include "init_db.hpp"
#include "nlohmann/json.hpp"
#include "rapidcsv.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

void requireDataLayout() {
    // Относительные пути seed/prepared_data внутри tables_config.json
    // резолвятся от текущего каталога (соглашение — запуск из build/src).
    // Проверяем каталог данных заранее: иначе парсер или загрузчик упали бы
    // с невнятной ошибкой «файл не найден» посреди работы.
    if (!std::filesystem::exists("../../database"))
        throw std::runtime_error(
            "не найден ../../database относительно текущего каталога (" +
            std::filesystem::current_path().string() +
            "): бинарники запускайте из build/src — оттуда резолвятся пути "
            "tables_config.json (см. README)");
}

pqxx::connection connect_or_throw(const std::string& dsn) {
    try {
        return pqxx::connection(dsn);
    } catch (const std::exception& e) {
        // Текст pqxx технический — даём контекст: что не так и куда смотреть.
        throw std::runtime_error(
            std::string("не удалось подключиться к PostgreSQL (проверьте "
                        "ATHANOR_PG_DSN и доступность сервера): ") +
            e.what());
    }
}

namespace {

/// Загружает CSV-файл в таблицу через COPY ... FROM STDIN (pqxx::stream_to).
/// Чтение файла выполняется приложением, поэтому права файловой системы на
/// стороне сервера PostgreSQL роли не играют. Файл читается библиотекой
/// rapidcsv (первая строка — заголовок, разделитель ','), строки данных
/// отдаются построчно через GetRow<std::string>.
void load_csv(pqxx::work& work, const std::string& table,
              const std::string& csv_path,
              const std::vector<std::string>& columns) {
    if (!std::ifstream(csv_path).good())
        throw std::runtime_error("Cannot open CSV file: " + csv_path);

    rapidcsv::Document doc(csv_path, rapidcsv::LabelParams(),
                           rapidcsv::SeparatorParams(','));

    auto const& conn = work.conn();
    pqxx::stream_to stream = pqxx::stream_to::raw_table(
        work, conn.quote_table(table), conn.quote_columns(columns));

    const size_t row_count = doc.GetRowCount();
    for (size_t r = 0; r < row_count; ++r) {
        const std::vector<std::string> cells = doc.GetRow<std::string>(r);
        if (cells.size() < columns.size())
            throw std::runtime_error(
                "CSV row " + std::to_string(r + 1) + " in " + csv_path +
                ": expected at least " + std::to_string(columns.size()) +
                " columns, got " + std::to_string(cells.size()));

        // Пустая ячейка CSV -> SQL NULL.
        std::vector<const char*> row;
        row.reserve(columns.size());
        for (size_t i = 0; i < columns.size(); ++i)
            row.push_back(cells[i].empty() ? nullptr : cells[i].c_str());
        stream.write_row(row);
    }
    stream.complete();
}

/// Синхронизирует identity-последовательность таблицы с текущим max(id).
void sync_identity_sequence(pqxx::work& work, const std::string& table_name) {
    work.exec("SELECT setval(pg_get_serial_sequence('" + table_name +
              "', 'id'), COALESCE((SELECT max(id) FROM " + table_name +
              "), 1))");
}

/// Описание prepared-таблицы из tables_config.json.
struct TableSpec {
    std::string name;
    std::vector<std::string> columns;
};

/// Собирает таблицы (с колонками) из конфига, чей path содержит подстроку
/// "prepared_data" (проверяется значение path из конфига, а не канонический
/// путь; сырые seed-файлы с разделителем ';' не трогаем).
std::vector<TableSpec>
collect_prepared_tables(const nlohmann::json& tables_cfg) {
    std::vector<TableSpec> specs;
    for (auto it = tables_cfg.begin(); it != tables_cfg.end(); ++it) {
        const std::string dir = it.value().value("path", "");
        if (dir.find("prepared_data") == std::string::npos) continue;

        TableSpec spec;
        spec.name = it.key();
        if (it.value().contains("columns") && it.value()["columns"].is_array())
            spec.columns =
                it.value()["columns"].get<std::vector<std::string>>();
        specs.push_back(std::move(spec));
    }
    return specs;
}

/// Строит порядок загрузки таблиц (родительские раньше дочерних) на основе
/// внешних ключей текущей схемы БД. Источник FK — information_schema
/// PostgreSQL, поэтому порядок всегда согласован с реальной схемой и не
/// требует поддержки вручную при добавлении новых таблиц и связей.
/// Детерминизм: на каждом шаге выбирается лексикографически первый кандидат.
std::vector<std::string> build_load_order(pqxx::work& work,
                                          const std::vector<TableSpec>& specs) {
    std::set<std::string> tables;
    for (const auto& spec : specs)
        tables.insert(spec.name);
    if (tables.empty()) return {};

    pqxx::result deps = work.exec(
        "SELECT DISTINCT tc.table_name AS child, ccu.table_name AS parent "
        "FROM information_schema.table_constraints tc "
        "JOIN information_schema.key_column_usage kcu "
        "  ON tc.constraint_name = kcu.constraint_name "
        " AND tc.constraint_schema = kcu.constraint_schema "
        "JOIN information_schema.constraint_column_usage ccu "
        "  ON tc.constraint_name = ccu.constraint_name "
        " AND tc.constraint_schema = ccu.constraint_schema "
        "WHERE tc.constraint_type = 'FOREIGN KEY' "
        "  AND tc.table_schema = 'public'");

    std::map<std::string, std::set<std::string>> parents_of;
    for (const auto& row : deps) {
        const std::string child = row["child"].as<std::string>();
        const std::string parent = row["parent"].as<std::string>();
        // Учитываем только рёбра между загружаемыми таблицами; self-edge
        // (FK таблицы на саму себя) на относительный порядок не влияет.
        if (tables.count(child) > 0 && tables.count(parent) > 0 &&
            child != parent)
            parents_of[child].insert(parent);
    }

    std::map<std::string, std::set<std::string>> children_of;
    std::map<std::string, size_t> indegree;
    for (const std::string& name : tables)
        indegree[name] = 0;
    for (const auto& [child, parents] : parents_of) {
        for (const std::string& parent : parents) {
            children_of[parent].insert(child);
            ++indegree[child];
        }
    }

    // Алгоритм Кана: таблица готова, когда разрешены все её FK-зависимости.
    std::set<std::string> ready;
    for (const auto& [name, deg] : indegree)
        if (deg == 0) ready.insert(name);

    std::vector<std::string> order;
    order.reserve(tables.size());
    while (!ready.empty()) {
        const std::string name = *ready.begin();
        ready.erase(ready.begin());
        order.push_back(name);
        for (const std::string& child : children_of[name])
            if (--indegree[child] == 0) ready.insert(child);
    }

    if (order.size() != tables.size())
        throw std::runtime_error(
            "Cyclic FK dependency detected among prepared_data tables");
    return order;
}

} // namespace

/// Простая миграция: файл выполняется как один SQL-скрипт.
/// Файлы миграций содержат ТОЛЬКО DDL (создание таблиц и индексов);
/// импорт данных выполняется отдельно в load_prepared_data().
void apply_migration(pqxx::connection& conn, const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open())
        throw std::runtime_error("Cannot open migration file: " + filepath);
    std::stringstream buffer;
    buffer << file.rdbuf();

    pqxx::work work(conn);
    work.exec(buffer.str());
    work.commit();
}

/// Загружает подготовленные CSV (database/prepared_data/) в таблицы БД.
/// Маппинг «таблица -> (path, columns)» берётся из tables_config.json;
/// грузятся только таблицы, чей path содержит подстроку prepared_data
/// (сырые seed-файлы с разделителем ';' — исходники парсера — не трогаем).
/// Порядок загрузки вычисляется автоматически из FK схемы БД (см.
/// build_load_order). После загрузки синхронизирует identity-последовательности
/// таблиц с id.
///
/// Идемпотентность (повторный запуск): перед загрузкой содержимое всех
/// prepared_data-таблиц удаляется оператором DELETE, выполняемым в обратном
/// топологическом порядке (дети раньше родителей) — это гарантирует
/// отсутствие FK-конфликтов при очистке и позволяет повторное заполнение 1:1
/// по CSV. Рантайм-данные (персонажи, квесты), ссылающиеся на эти таблицы,
/// при этом не удаляются — в отличие от TRUNCATE CASCADE.
void load_prepared_data(pqxx::connection& conn,
                        const std::string& config_path) {
    std::ifstream cfg_file(config_path);
    if (!cfg_file.is_open())
        throw std::runtime_error("Cannot open tables config: " + config_path);
    nlohmann::json cfg;
    cfg_file >> cfg;

    const std::vector<TableSpec> specs =
        collect_prepared_tables(cfg["tables_configs"]);

    pqxx::work work(conn);
    const std::vector<std::string> order = build_load_order(work, specs);

    std::map<std::string, const TableSpec*> by_name;
    for (const auto& spec : specs)
        by_name[spec.name] = &spec;

    // Очистка в обратном топологическом порядке (дети раньше родителей):
    // каждый DELETE свободен от FK-зависимостей на очищаемые таблицы.
    // Внешние рантайм-ссылки на prepared_data приводят к ошибке FK при
    // очистке — безопасное поведение, ничего не удаляется молчаливо.
    auto const& conn_ref = work.conn();
    for (auto it = order.rbegin(); it != order.rend(); ++it)
        work.exec("DELETE FROM " + conn_ref.quote_name(*it));

    for (const std::string& table_name : order) {
        const TableSpec* spec = by_name.at(table_name);
        load_csv(work, spec->name,
                 cfg["tables_configs"][spec->name].value("path", "") +
                     spec->name + ".csv",
                 spec->columns);

        if (std::find(spec->columns.begin(), spec->columns.end(), "id") !=
            spec->columns.end())
            sync_identity_sequence(work, spec->name);
    }
    work.commit();
}