#pragma once

#include <string>
#include <vector>

class PseudonorStoneHandler {
public:
    void operator()(const std::vector<std::string>& columns);
};