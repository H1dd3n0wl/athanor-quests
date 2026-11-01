#pragma once

#include "CommandBus.hpp"
#include "SessionStore.hpp"
#include "CharacterService.hpp"
#include "TravelService.hpp"
#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"

#include <tgbot/tgbot.h>

namespace bot {

// Маршрутизация текста без «/» (кнопки reply-меню и ответы на ожидания) —
// одна точка для бота (BotApp::registerHandlers) и симулятора нажатий
// (src/sim_main.cpp): никаких расхождений живого бота и проверки.
//
// Правила:
// 1. Сначала — тексты кнопок reply-меню: они всегда навигация
//    (идемпотентность, в т.ч. при активном ожидании ввода — кнопка его
//    отменяет).
// 2. Затем — активные ожидания ввода (Input::SearchQuery и др.).
// 3. Далее — кнопки по Session::screen (Main → CharacterMenu → SkillsMenu).
// 3. После рестарта бота сессия сбрасывается (screen = Main), а
//    reply-клавиатура у клиента осталась прежней: кнопки вложенных меню
//    маршрутизируются по содержимому, чтобы меню «восстанавливалось»
//    само (см. ТЗ diagrams/prompt.txt).
void handleMenuText(TgBot::Bot& tg, SessionStore& sessions,
                    game::CharacterService& chars,
                    game::TravelService& travel,
                    repository::CharacterDao& dao,
                    const repository::Catalog& cat,
                    TgBot::Message::Ptr message);

}  // namespace bot
