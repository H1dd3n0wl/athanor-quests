#pragma once

#include "csv_table.hpp"
#include <string>
#include <vector>

class AthanorSpellHandler {
public:
    AthanorSpellHandler();
    void operator()(const std::vector<std::string>& columns);

private:
    CsvTable resultTable_;
    CsvTable elementsTable_;
    CsvTable spellTypeTable_;
    CsvTable spellElementTable_;
};