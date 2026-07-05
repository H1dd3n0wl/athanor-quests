#pragma once

#include <string>
#include <vector>

class PseudonorHorseHandler {
public:
    void operator()(const std::vector<std::string>& columns);
};