#pragma once

#include "csv_table.hpp"
#include <string>
#include <vector>

class PseudonorStoneHandler {
public:
    PseudonorStoneHandler();
    void operator()(const std::vector<std::string>& columns);

private:
    CsvTable resultTable_;
    CsvTable rarityTable_;
};