#pragma once

#include <string>

namespace model {

// Тип заклинания (Хаос/Призыв/Свет/Тьма).
struct SpellType {
    int id = 0;
    std::string name;
};

}  // namespace model