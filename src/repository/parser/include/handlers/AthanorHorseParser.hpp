#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class AthanorHorseParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> resultTable_;
    std::shared_ptr<CsvTable> rarityTable_;
    std::shared_ptr<CsvTable> horseToElementTable_;
    std::shared_ptr<CsvTable> elementsTable_;

public:
    AthanorHorseParser(std::shared_ptr<CsvTable> athanor_horse_table,
                       std::shared_ptr<CsvTable> resultTable,
                       std::shared_ptr<CsvTable> rarityTable,
                       std::shared_ptr<CsvTable> horseToElementTable,
                       std::shared_ptr<CsvTable> elementsTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};