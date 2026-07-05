#include "handlers/pseudonor_artifact.hpp"
#include <iostream>

void PseudonorArtifactHandler::operator()(
    const std::vector<std::string>& columns) {
    std::cout << "I'm an Pseudonor artifact csv parser!\n";
}