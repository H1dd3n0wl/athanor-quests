#pragma once

#include <rapidcsv.h>
#include <string>
#include <vector>

class CsvTable {
public:
    CsvTable() = default;
    CsvTable(const std::string& filename,
             const std::vector<std::string>& headers);
    int findRow(const std::string& column, const std::string& value) const;
    int getId(size_t& rowIndex) const;
    size_t rowCount() const;
    void appendRow(const std::vector<std::string>& row);

private:
    std::string filename_;
    std::vector<std::string> headers_;
    rapidcsv::Document doc_;

    void createEmptyFile();
};