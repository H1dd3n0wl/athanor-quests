#pragma once

#include <optional>

namespace model {

// Экземпляр предмета: ссылка на шаблон (templateId), владелец (nullopt —
// предмет не у персонажа), мир, где предмет лежит (nullopt — вне мира:
// склад, дорога, предмет без владельца), прочность (nullopt — не задана).
//
// Мир — не «мир шаблона», а место хранения: пройдя портал, персонаж
// оставляет вещи в старом мире, и они лежат там с прежним worldId
// (см. game::TravelService).
struct ItemInstance {
    int id = 0;
    int templateId = 0;
    std::optional<int> ownerId;
    std::optional<int> worldId;
    std::optional<int> durability;
};

}  // namespace model