#pragma once

#include <optional>
#include <string>

namespace model {

// Игрок = Telegram-аккаунт. Может владеть несколькими персонажами;
// active_character_id указывает на текущего выбранного (NULL = нет выбора).
struct Player {
    int id = 0;
    int64_t telegramId = 0;
    std::string displayName;
    std::optional<int> activeCharacterId;
};

}  // namespace model