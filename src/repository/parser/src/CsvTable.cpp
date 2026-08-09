#include "CsvTable.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <unordered_map>

CsvTable::CsvTable(const tableConfig& cfg)
    : last_used_id(0), file_(cfg.filepath + cfg.table_name + ".csv"),
      delim_(cfg.delimiter), columns_(cfg.columns) {
    if (std::ifstream(file_).good()) {
        doc_.Load(file_, rapidcsv::LabelParams(),
                  rapidcsv::SeparatorParams(delim_));
        init_last_used_id_();
    } else {
        create_empty_table_();
    }
}

int CsvTable::getRowIdx(const std::string& column_name,
                        const std::string& data) {
    auto column_values = doc_.GetColumn<std::string>(column_name);
    auto it = std::find(column_values.begin(), column_values.end(), data);
    if (it != column_values.end()) {
        return std::distance(column_values.begin(), it);
    }
    return -1;
}

int CsvTable::getId(int row_idx) { return doc_.GetCell<int>("id", row_idx); }

int CsvTable::getOrCreateIdByName(const std::string& name) {
    int row_idx = getRowIdx("name", name);
    if (row_idx == -1) {
        std::vector<std::string> create_row;
        int id = last_used_id + 1;
        for (const auto& col : columns_) {
            if (col == "id") {
                create_row.push_back(std::to_string(id));
            } else if (col == "name") {
                create_row.push_back(name);
            } else {
                create_row.emplace_back();
            }
        }
        appendRow(create_row);
        return id;
    }

    return getId(row_idx);
}

int CsvTable::getLastId() { return last_used_id; }

int CsvTable::rowCount() const { return doc_.GetRowCount(); }

bool CsvTable::hasRow(const std::vector<std::string>& row) {
    std::unordered_map<std::string, std::string> column_value;
    for (int i = 0; i < columns_.size(); ++i) {
        if (columns_[i].find("id") != std::string::npos) {
            column_value[columns_[i]] = row[i];
        }
    }
    int mp_size = column_value.size();
    std::unordered_map<int, int> check_mp;
    for (auto [col, val] : column_value) {
        auto column_values = doc_.GetColumn<std::string>(col);
        auto it = column_values.begin();
        while ((it = std::find(it, column_values.end(), val)) !=
               column_values.end()) {
            int index = std::distance(column_values.begin(), it);
            check_mp[index]++;
            ++it;
        }
    }
    for (auto [_, v] : check_mp) {
        if (v == mp_size) {
            return true;
        }
    }
    return false;
}

std::vector<std::string> CsvTable::getRow(int row_idx) {
    return doc_.GetRow<std::string>(row_idx);
}

void CsvTable::appendRow(const std::vector<std::string>& row) {
    if (hasRow(row)) {
        return;
    }
    last_used_id++;
    doc_.InsertRow<std::string>(doc_.GetRowCount(), row);
    doc_.Save(file_);
}

void CsvTable::clear() {
    last_used_id = 0;
    std::ofstream file(file_);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open file for clearing: " + file_);
    }
    for (size_t i = 0; i < columns_.size(); ++i) {
        file << columns_[i];
        if (i != columns_.size() - 1) {
            file << delim_;
        }
    }
    file << "\n";
    file.close();
    doc_.Load(file_, rapidcsv::LabelParams(),
              rapidcsv::SeparatorParams(delim_));
}

void CsvTable::init_last_used_id_() {
    if (doc_.GetRowCount() == 0) {
        return;
    }

    auto column_names = doc_.GetColumnNames();
    if (std::find(column_names.begin(), column_names.end(), "id") ==
        column_names.end()) {
        return;
    }

    auto ids = doc_.GetColumn<int>("id");
    if (!ids.empty()) {
        last_used_id = *std::max_element(ids.begin(), ids.end());
    }
}

void CsvTable::create_empty_table_() {
    std::ofstream file(file_);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot create file: " + file_);
    }
    for (size_t i = 0; i < columns_.size(); ++i) {
        file << columns_[i];
        if (i != columns_.size() - 1) {
            file << delim_;
        }
    }
    file << "\n";
    file.close();
    doc_.Load(file_, rapidcsv::LabelParams(),
              rapidcsv::SeparatorParams(delim_));
}