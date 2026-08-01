#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class AthanorFractionParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> athanorFractionTable_;
    std::shared_ptr<CsvTable> resultTable_;

public:
    AthanorFractionParser(std::shared_ptr<CsvTable> athanorFractionTable,
                          std::shared_ptr<CsvTable> resultTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};