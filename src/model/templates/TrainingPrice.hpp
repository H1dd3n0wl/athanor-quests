#pragma once

#include <string>

namespace model {

// Цена обучения навыка: сетка по миру, группе навыка, категории и ступени.
// skillGroup — 'basic' (категории I..VI, 4 ступени) или 'mage' (I..IV,
// 5 ступеней). Атанорские цены в рр; при обучении из Псевдонора — в сс
// по курсу 1 сс = 2 рр (см. TrainingService).
struct TrainingPrice {
    int id = 0;
    int worldId = 0;
    std::string skillGroup;
    int category = 0;
    int step = 0;
    int price = 0;
};

}  // namespace model
