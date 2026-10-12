#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class PseudonorItemParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> pseudonorItemTable_;
    std::shared_ptr<CsvTable> resultTable_;
    std::shared_ptr<CsvTable> elementsTable_;
    std::shared_ptr<CsvTable> rarityTable_;
    std::shared_ptr<CsvTable> fractionsTable_;
    std::shared_ptr<CsvTable> stonesTable_;
    std::shared_ptr<CsvTable> itemToElementTable_;
    std::shared_ptr<CsvTable> itemToFractionTable_;
    std::shared_ptr<CsvTable> itemToStoneTable_;
    std::shared_ptr<CsvTable> equipmentTypeTable_;

    void parseArmor(const std::vector<std::string>& row);

public:

    PseudonorItemParser(std::shared_ptr<CsvTable> pseudonorItemTable,
                        std::shared_ptr<CsvTable> resultTable,
                        std::shared_ptr<CsvTable> elementsTable,
                        std::shared_ptr<CsvTable> rarityTable,
                        std::shared_ptr<CsvTable> fractionsTable,
                        std::shared_ptr<CsvTable> stonesTable,
                        std::shared_ptr<CsvTable> itemToElementTable,
                        std::shared_ptr<CsvTable> itemToFractionTable,
                        std::shared_ptr<CsvTable> itemToStoneTable,
                        std::shared_ptr<CsvTable> equipmentTypeTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};