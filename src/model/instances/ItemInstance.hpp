#pragma once

#include <optional>

namespace model {

// Экземпляр предмета: ссылка на шаблон (templateId), владелец (nullopt —
// предмет не у персонажа), прочность (nullopt — прочность не задана).
struct ItemInstance {
    int id = 0;
    int templateId = 0;
    std::optional<int> ownerId;
    std::optional<int> durability;
};

}  // namespace model