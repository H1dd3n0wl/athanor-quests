#pragma once

#include "csv_table.hpp"
#include <string>
#include <vector>

class PseudonorHorseHandler {
public:
    PseudonorHorseHandler();
    void operator()(const std::vector<std::string>& columns);

private:
    CsvTable resultTable_;
    CsvTable rarityTable_;
    CsvTable horseToElementTable_;
    CsvTable elementsTable_;
};