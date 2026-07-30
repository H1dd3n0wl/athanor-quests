#include "CsvTable.hpp"

CsvTable::CsvTable(const tableConfig& cfg)
    : last_used_id(0), file_(cfg.filepath + cfg.table_name + ".csv"),
      delim_(cfg.delimiter), columns_(cfg.columns) {
    if (std::ifstream(file_).good()) {
        doc_.Load(file_, rapidcsv::LabelParams(),
                  rapidcsv::SeparatorParams(delim_));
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

int CsvTable::getLastId() { return last_used_id; }

int CsvTable::rowCount() const { return doc_.GetRowCount(); }

std::vector<std::string> CsvTable::getRow(int row_idx) {
    return doc_.GetRow<std::string>(row_idx);
}

void CsvTable::appendRow(const std::vector<std::string>& row) {
    last_used_id++;
    doc_.InsertRow<std::string>(doc_.GetRowCount(), row);
    doc_.Save(file_);
}

void CsvTable::create_empty_table_() {
    std::ofstream file(file_);
    for (size_t i = 0; i < columns_.size(); ++i) {
        file << columns_[i];
        if (i != columns_.size() - 1) file << ",";
    }
    file << "\n";
    file.close();
    doc_.Load(file_);
}
