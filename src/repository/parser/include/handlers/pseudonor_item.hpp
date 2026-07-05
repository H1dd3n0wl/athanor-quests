#pragma once

#include <string>
#include <vector>

class PseudonorItemHandler {
public:
    void operator()(const std::vector<std::string>& columns);
};