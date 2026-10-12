#pragma once

#include <optional>

namespace model {

// Экземпляр предмета: ссылка на шаблон, владелец (NULL = вне персонажа),
// прочность. Позже сюда добавляются качество, уровень, привязка и т.п.
struct ItemInstance {
    int id = 0;
    int templateId = 0;
    std::optional<int> ownerId;
    std::optional<int> durability;
};

}  // namespace model