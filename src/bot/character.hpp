#pragma once

#include "CommandBus.hpp"
#include "SessionStore.hpp"
#include "CharacterService.hpp"
#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"

#include <tgbot/tgbot.h>

namespace bot::chars {

// Персонажи в боте: /characters (список + выбор активного), /newchar (диалог
// имя → мир → класс → начальный круг Мага) и делегирование текстового ввода.
// Все мутации — через game::CharacterService.

// Регистрирует команды и колбэки "csel:*/nc:*".
void registerCharacter(CommandBus& bus, TgBot::Bot& tg,
                       SessionStore& sessions, game::CharacterService& chars,
                       repository::CharacterDao& dao,
                       const repository::Catalog& cat);

// Текст, введённый при ожидании имени нового персонажа (вызывается из
// текстового обработчика BotApp::registerHandlers при Input::CharName).
void handleNameInput(TgBot::Bot& tg, SessionStore& sessions,
                     const repository::Catalog& cat,
                     TgBot::Message::Ptr message);

// Лист активного персонажа с кнопками разделов (вещи, навыки, заклинания,
// артефакты, армия, портал, имущество других миров). Публичная точка
// отрисовки: её же использует портал после перехода, чтобы показать лист
// уже в новом мире.
void sendSheet(TgBot::Bot& tg, game::CharacterService& chars,
               const repository::Catalog& cat, std::int64_t chatId);

}  // namespace bot::chars
