#pragma once

#include <string>
#include <vector>

class PseudonorSpellHandler {
public:
    void operator()(const std::vector<std::string>& columns);
};
