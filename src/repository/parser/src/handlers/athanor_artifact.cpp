#include "handlers/athanor_artifact.hpp"
#include <iostream>

void AthanorArtifactHandler::operator()(
    const std::vector<std::string>& columns) {
    std::string name = columns[0];
    std::string slot = columns[1];
    std::string rarity = columns[2];
    std::string desc = columns[3];
}