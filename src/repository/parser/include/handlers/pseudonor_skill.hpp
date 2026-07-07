#pragma once

#include "csv_table.hpp"
#include <string>
#include <vector>

class PseudonorSkillHandler {
public:
    PseudonorSkillHandler();
    void operator()(const std::vector<std::string>& columns);

private:
    CsvTable resultTable_;
    CsvTable characterClassTable_;
    CsvTable skillTypeTable_;
    CsvTable skillRequirementsTable_;
    CsvTable skillCustomRequirementsTable_;
};