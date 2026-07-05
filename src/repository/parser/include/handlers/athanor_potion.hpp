#pragma once

#include "csv_table.hpp"
#include <string>
#include <vector>

class AthanorPotionHandler {
public:
    AthanorPotionHandler();
    void operator()(const std::vector<std::string>& columns);

private:
    CsvTable resultTable_;
};
