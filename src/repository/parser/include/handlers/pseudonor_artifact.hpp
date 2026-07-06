#pragma once

#include "csv_table.hpp"
#include <string>
#include <vector>

class PseudonorArtifactHandler {
public:
    PseudonorArtifactHandler();
    void operator()(const std::vector<std::string>& columns);

private:
    CsvTable resultTable_;
    CsvTable artifactSlotTable_;
    CsvTable artifactGroupTable_;
};