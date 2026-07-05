#pragma once

#include "csv_table.hpp"
#include <rapidcsv.h>
#include <string>
#include <vector>

class AthanorArtifactHandler {
public:
    AthanorArtifactHandler();

    void operator()(const std::vector<std::string>& columns);

private:
    CsvTable resultTable_;
    CsvTable artifactSlotTable_;
    CsvTable rarityTable_;
};