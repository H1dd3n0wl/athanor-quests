#pragma once

#include "csv_table.hpp"
#include <string>
#include <vector>

class PseudonorFractionHandler {
public:
    PseudonorFractionHandler();
    void operator()(const std::vector<std::string>& columns);

private:
    CsvTable resultTable_;
};