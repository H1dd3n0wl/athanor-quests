#pragma once

#include "CommandBus.hpp"
#include "SessionStore.hpp"
#include "CharacterService.hpp"
#include "EquipmentService.hpp"
#include "dao/Catalog.hpp"

#include <tgbot/tgbot.h>

namespace bot::inv {

// Инвентарь (/inventory): список экземпляров и слотов экипировки с
// inline-кнопками «Надеть/Снять». Проверки — целиком на стороне
// game::EquipmentService (Древнее мастерство, слоты, замена).

// Регистрирует команду /inventory и колбэки "iv:*".
void registerInventory(CommandBus& bus, TgBot::Bot& tg,
                       game::CharacterService& chars,
                       game::EquipmentService& equipment,
                       const repository::Catalog& cat);

}  // namespace bot::inv
