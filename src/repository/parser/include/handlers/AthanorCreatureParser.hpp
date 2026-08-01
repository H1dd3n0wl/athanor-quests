#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class AthanorCreatureParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> athanorCreatureTable_;
    std::shared_ptr<CsvTable> resultTable_;
    std::shared_ptr<CsvTable> fractionTable_;
    std::shared_ptr<CsvTable> creatureHabitationTable_;

public:
    AthanorCreatureParser(std::shared_ptr<CsvTable> athanorCreatureTable,
                          std::shared_ptr<CsvTable> resultTable,
                          std::shared_ptr<CsvTable> fractionTable,
                          std::shared_ptr<CsvTable> creatureHabitationTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};