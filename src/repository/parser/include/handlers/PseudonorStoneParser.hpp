#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class PseudonorStoneParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> resultTable_;
    std::shared_ptr<CsvTable> rarityTable_;

public:
    PseudonorStoneParser(std::shared_ptr<CsvTable> pseudonorStoneTable,
                         std::shared_ptr<CsvTable> resultTable,
                         std::shared_ptr<CsvTable> rarityTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};