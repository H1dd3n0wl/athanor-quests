#pragma once

#include "rapidcsv.h"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Описание одной таблицы из tables_config.json: путь к каталогу, разделитель,
// упорядоченный список колонок и флаг generated (таблица очищается и
// перезаписывается парсерами при каждом прогоне).
struct tableConfig {
    std::string table_name;
    std::string filepath;
    char delimiter;
    std::vector<std::string> columns;
    bool generated = false;
};

class CsvTable {
public:
    CsvTable() = default;
    explicit CsvTable(const tableConfig& cfg);

    // О(1) поиск индекса строки по значению колонки (первое совпадение).
    int getRowIdx(const std::string& column_name, const std::string& data) const;
    int getId(int row_idx) const;
    // Возвращает id строки с именем name; если имени в таблице нет —
    // добавляет строку-заглушку (только id и name, остальные колонки пустые)
    // и возвращает её id. Именно этот побочный эффект диктует порядок
    // парсинга в ParserRegistry: владельцы справочников обязаны отработать
    // раньше парсеров, которые обращаются сюда.
    int getOrCreateIdByName(const std::string& name);
    int getLastId() const;
    int rowCount() const;
    bool hasRow(const std::vector<std::string>& row) const;
    std::vector<std::string> getRow(int row_idx) const;

    // Добавляет строку (с дедупликацией по id-колонкам). Возвращает true,
    // если строка реально вставлена. Файл на диск не пишется — см. save().
    bool appendRow(const std::vector<std::string>& row);

    void clear();
    // Записывает на диск один раз, только если данные менялись.
    void save();

    ~CsvTable() = default;

private:
    void create_empty_table_();
    void init_last_used_id_();
    void build_index_();
    std::vector<size_t> id_columns_() const;
    std::string make_id_key_(const std::vector<std::string>& row) const;

    int last_used_id_ = 0;
    bool dirty_ = false;
    std::string file_;
    char delim_ = ',';
    std::vector<std::string> columns_;
    rapidcsv::Document doc_;

    // Индекс: имя колонки -> (значение -> первый индекс строки).
    std::unordered_map<std::string, std::unordered_map<std::string, int>>
        index_;
    // Множество составных ключей id-колонок уже вставленных строк.
    std::unordered_set<std::string> id_keys_;
};