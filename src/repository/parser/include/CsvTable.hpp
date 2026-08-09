#pragma once

#include "rapidcsv.h"
#include <string>
#include <vector>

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
    CsvTable(const tableConfig& cfg);

    int getRowIdx(const std::string& column_name, const std::string& data);
    int getId(int row_idx);
    int getOrCreateIdByName(const std::string& name);
    int getLastId();
    int rowCount() const;
    bool hasRow(const std::vector<std::string>& row);
    std::vector<std::string> getRow(int row_idx);
    void appendRow(const std::vector<std::string>& row);
    void clear();

    ~CsvTable() = default;

private:
    int last_used_id = 0;
    std::string file_;
    char delim_;
    std::vector<std::string> columns_;
    rapidcsv::Document doc_;

    void create_empty_table_();
    void init_last_used_id_();
};