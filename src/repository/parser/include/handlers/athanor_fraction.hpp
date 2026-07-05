#pragma once

#include "csv_table.hpp"
#include <string>
#include <vector>

class AthanorFractionHandler {
public:
    AthanorFractionHandler();

    void operator()(const std::vector<std::string>& columns);

private:
    CsvTable resultTable_;
};
