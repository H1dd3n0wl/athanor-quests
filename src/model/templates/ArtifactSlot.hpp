#pragma once

#include <string>

namespace model {

// 12 слотов артефактов.
struct ArtifactSlot {
    int id = 0;
    std::string name;
};

}  // namespace model