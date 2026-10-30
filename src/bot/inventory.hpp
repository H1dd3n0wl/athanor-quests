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
void registerInventory(CommandBus& bus, TgBot::Bot& tg, SessionStore& sessions,
                       game::CharacterService& chars,
                       game::EquipmentService& equipment,
                       const repository::Catalog& cat);

// [Инвентарь] главного меню (diagrams/prompt.txt): простой текстовый список
// имущества, деньги с валютой мира и произвольные записи (V7).
void showInventoryText(TgBot::Bot& tg, repository::CharacterDao& dao,
                       game::CharacterService& chars,
                       const repository::Catalog& cat, std::int64_t chatId);

// Текст при ожидании строки инвентаря (Input::InventoryNote): дописывает
// её в инвентарь текущего мира активного персонажа.
void handleNoteInput(TgBot::Bot& tg, SessionStore& sessions,
                     repository::CharacterDao& dao,
                     game::CharacterService& chars,
                     const repository::Catalog& cat,
                     TgBot::Message::Ptr message);

}  // namespace bot::inv
