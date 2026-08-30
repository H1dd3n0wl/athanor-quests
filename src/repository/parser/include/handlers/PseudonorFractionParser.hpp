#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class PseudonorFractionParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> pseudonorFractionTable_;
    std::shared_ptr<CsvTable> resultTable_;

public:
    PseudonorFractionParser(std::shared_ptr<CsvTable> pseudonorFractionTable,
                            std::shared_ptr<CsvTable> resultTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};