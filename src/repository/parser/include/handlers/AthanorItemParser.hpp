#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class AthanorItemParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> athanorItemTable_;
    std::shared_ptr<CsvTable> resultTable_;
    std::shared_ptr<CsvTable> elementsTable_;
    std::shared_ptr<CsvTable> rarityTable_;
    std::shared_ptr<CsvTable> fractionsTable_;
    std::shared_ptr<CsvTable> itemToElementTable_;
    std::shared_ptr<CsvTable> itemToFractionTable_;
    std::shared_ptr<CsvTable> equipmentTypeTable_;

    void parseArmor(const std::vector<std::string>& row);

public:
    AthanorItemParser(std::shared_ptr<CsvTable> athanorItemTable,
                      std::shared_ptr<CsvTable> resultTable,
                      std::shared_ptr<CsvTable> elementsTable,
                      std::shared_ptr<CsvTable> rarityTable,
                      std::shared_ptr<CsvTable> fractionsTable,
                      std::shared_ptr<CsvTable> itemToElementTable,
                      std::shared_ptr<CsvTable> itemToFractionTable,
                      std::shared_ptr<CsvTable> equipmentTypeTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};
