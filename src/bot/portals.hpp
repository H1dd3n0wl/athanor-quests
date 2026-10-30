#pragma once

#include "CharacterService.hpp"
#include "CommandBus.hpp"
#include "TravelService.hpp"
#include "dao/Catalog.hpp"

#include <tgbot/tgbot.h>

namespace bot::tp {

// Портал между измерениями (/portal, кнопка «🚪 Портал» на листе): с 15
// уровня персонаж может уйти в другой мир. Переход переносит только самого
// персонажа — вещи, экипировка, артефакты и лошади остаются в прежнем мире
// (см. V6__world_portals.sql и game::TravelService); вернувшись, персонаж
// находит их на месте.
//
// Экраны: список миров (tp:list) → подтверждение (tp:go:<id>) → переход
// (tp:yes:<id>) или отказ (tp:no). После перехода показывается лист уже в
// новом мире (chars::sendSheet).

// Регистрирует команду /portal и колбэки "tp:*".
void registerPortals(CommandBus& bus, TgBot::Bot& tg,
                     game::CharacterService& chars,
                     game::TravelService& travel,
                     const repository::Catalog& cat);

// Экран списка порталов: миры-куда (с 15 уровня) или отказ по уровню.
// Общая точка входа для команды /portal и подэкрана кнопки «Портал» —
// тот же список, что открывается колбэком tp:list.
void showPortalList(TgBot::Bot& tg, game::CharacterService& chars,
                    game::TravelService& travel,
                    const repository::Catalog& cat, std::int64_t chatId);

}  // namespace bot::tp
