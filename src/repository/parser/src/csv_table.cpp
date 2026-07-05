#include "csv_table.hpp"
#include <algorithm>
#include <fstream>
#include <stdexcept>

CsvTable::CsvTable(const std::string& filename,
                   const std::vector<std::string>& headers)
    : filename_(filename), headers_(headers) {

    if (headers.empty()) {
        throw std::invalid_argument("Headers cannot be empty");
    }

    if (std::ifstream(filename).good()) {
        doc_.Load(filename);
        if (doc_.GetColumnCount() != headers.size()) {
            throw std::runtime_error("Column count mismatch in existing file");
        }
    } else {
        createEmptyFile();
    }
}

int CsvTable::findRow(const std::string& column,
                      const std::string& value) const {
    auto columnValues = doc_.GetColumn<std::string>(column);
    auto it = std::find(columnValues.begin(), columnValues.end(), value);
    if (it != columnValues.end()) {
        return std::distance(columnValues.begin(), it);
    }
    return -1;
}

int CsvTable::getId(size_t& rowIndex) const {
    return doc_.GetCell<int>("id", rowIndex);
}

size_t CsvTable::rowCount() const { return doc_.GetRowCount(); }

void CsvTable::appendRow(const std::vector<std::string>& row) {
    doc_.InsertRow<std::string>(doc_.GetRowCount(), row);
    doc_.Save(filename_);
}

void CsvTable::createEmptyFile() {
    std::ofstream file(filename_);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot create file: " + filename_);
    }
    for (size_t i = 0; i < headers_.size(); ++i) {
        file << headers_[i];
        if (i != headers_.size() - 1) file << ",";
    }
    file << "\n";
    file.close();
    doc_.Load(filename_);
}
