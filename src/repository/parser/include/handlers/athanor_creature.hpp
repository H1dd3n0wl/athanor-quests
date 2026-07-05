#pragma once

#include "csv_table.hpp"
#include <string>
#include <vector>

class AthanorCreatureHandler {
public:
    AthanorCreatureHandler();

    void operator()(const std::vector<std::string>& columns);

private:
    CsvTable resultTable_;
    CsvTable fractionsTable_;
    CsvTable creatureToFractionTable_;
};
