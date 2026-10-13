#pragma once

#include <string>

namespace model {

// Слот надевания артефакта (таблица artifact_slot).
struct ArtifactSlot {
    int id = 0;
    std::string name;
};

}  // namespace model