#pragma once

#include <string>
#include <vector>

class PseudonorSkillHandler {
public:
    void operator()(const std::vector<std::string>& columns);
};