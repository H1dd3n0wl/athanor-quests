#pragma once

#include "CharacterService.hpp"
#include "CommandBus.hpp"
#include "SessionStore.hpp"
#include "TravelService.hpp"
#include "dao/Catalog.hpp"

#include <tgbot/tgbot.h>

#include <cstdint>
#include <string>

namespace bot::tp {

// Путешествие — переход к фракции выбранного измерения. Reply-меню
// [Атанор]/[Псевдонор]/[Назад] задаёт область поиска; запрос игрока ищет
// фракции этого мира (game::findFractions), выбор открывает карточку и
// подтверждение. Переход к стране своего мира (смена фракции) доступен
// всегда; в другое измерение — портал с 15 уровня: имущество остаётся
// в прежнем мире (V6, game::TravelService), деньги раздельные. Выбранная
// фракция записывается персонажу; после перехода — сводка и лист.
//
// Экраны: выбор измерения (reply-меню Screen::TravelMenu) → ожидание
// запроса (Input::FractionQuery) → результаты с пагинацией (tp:page:) →
// карточка и подтверждение (tp:frac:) → переход (tp:yes:<мир>:<фракция>)
// или отмена (tp:no). После перехода — лист уже в новом месте
// (chars::sendSheet), reply-меню возвращается в главное.

// Регистрирует команду /portal и колбэки "tp:*".
void registerPortals(CommandBus& bus, TgBot::Bot& tg, SessionStore& sessions,
                     game::CharacterService& chars,
                     game::TravelService& travel,
                     const repository::Catalog& cat);

// Экран выбора измерения: reply-меню [Атанор]/[Псевдонор]/[Назад]
// (Session::Screen::TravelMenu). Общая точка входа команды /portal и
// кнопки [Путешествие] главного меню.
void showWorldMenu(TgBot::Bot& tg, SessionStore& sessions,
                   game::CharacterService& chars,
                   const repository::Catalog& cat, std::int64_t chatId);

// Выбор измерения (текст кнопки «Атанор»/«Псевдонор» резолвится в id по
// справочнику): проверка портального порога (только чужой мир) и запуск
// поиска фракций — ожидание запроса (Input::FractionQuery).
void startFractionSearch(TgBot::Bot& tg, SessionStore& sessions,
                         game::CharacterService& chars,
                         game::TravelService& travel,
                         const repository::Catalog& cat,
                         std::int64_t chatId, const std::string& worldName);

// Текст, введённый при ожидании запроса фракций (Input::FractionQuery,
// вызывается из текстового маршрутизатора): поиск по фракциям выбранного
// мира, пустой результат оставляет ожидание.
void handleFractionQueryInput(TgBot::Bot& tg, SessionStore& sessions,
                              game::CharacterService& chars,
                              game::TravelService& travel,
                              const repository::Catalog& cat,
                              std::int64_t chatId, const std::string& text);

}  // namespace bot::tp
