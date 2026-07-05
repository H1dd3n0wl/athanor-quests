#pragma once

#include <string>
#include <vector>

class PseudonorArtifactHandler {
public:
    void operator()(const std::vector<std::string>& columns);
};