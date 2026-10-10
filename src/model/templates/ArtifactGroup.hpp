#pragma once

#include <string>

namespace model {

// Группа псевдонор-артефактов (Тёмное Управление, Мечта Политика, ...).
struct ArtifactGroup {
    int id = 0;
    std::string name;
};

}  // namespace model