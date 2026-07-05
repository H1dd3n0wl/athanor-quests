#pragma once

#include <string>
#include <vector>

class PseudonorFractionHandler {
public:
    void operator()(const std::vector<std::string>& columns);
};