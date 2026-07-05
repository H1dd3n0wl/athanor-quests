#pragma once

#include "csv_table.hpp"
#include <string>
#include <vector>

class AthanorItemHandler {
public:
    AthanorItemHandler();
    void operator()(const std::vector<std::string>& columns);

private:
    CsvTable resultTable_;
    CsvTable elementsTable_;
    CsvTable rarityTable_;
    CsvTable fractionsTable_;
    CsvTable itemToElementTable_;
    CsvTable itemToFractionTable_;
};