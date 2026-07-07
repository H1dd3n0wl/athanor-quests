#pragma once

#include "csv_table.hpp"
#include <string>
#include <vector>

class PseudonorItemHandler {
public:
    PseudonorItemHandler();
    void operator()(const std::vector<std::string>& columns);

private:
    CsvTable resultTable_;
    CsvTable elementsTable_;
    CsvTable rarityTable_;
    CsvTable fractionsTable_;
    CsvTable itemToElementTable_;
    CsvTable itemToFractionTable_;
    CsvTable stonesTable_;
    CsvTable itemToStoneTable_;
};