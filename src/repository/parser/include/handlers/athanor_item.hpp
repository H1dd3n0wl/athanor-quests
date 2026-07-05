#pragma once

#include <vector>
#include <string>

class AthanorItemHandler {
public:
    void operator()(const std::vector<std::string>& columns);
};