#pragma once

#include <rapidcsv.h>
#include <string>
#include <vector>

class AthanorArtifactHandler {
public:
    void operator()(const std::vector<std::string>& columns);

private:
    std::string resultPath_ =
        "../../database/prepared_data/atanor_artifacts.csv";
};