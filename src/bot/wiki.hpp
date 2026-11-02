#pragma once

#include "CommandBus.hpp"
#include "SessionStore.hpp"
#include "dao/Catalog.hpp"

#include <tgbot/tgbot.h>

namespace bot::wiki {

// Вики-браузер: глобальный поиск /search (имя + описание, все категории),
// сгруппированная сводка, страницы списков и карточки с inline-кнопками.
//
// Состояние колбэков не хранит указатели: страница/карточка пересчитывают
// результаты из session.lastQuery.

// Регистрирует команду /search и колбэки "wiki:*".
void registerWiki(CommandBus& bus, TgBot::Bot& tg, SessionStore& sessions,
                  const repository::Catalog& cat);

// Открывает флоу поиска: ожидание запроса одним текстом (кнопка
// [Справочник] главного меню и команда /search — одно и то же).
void startSearch(TgBot::Bot& tg, SessionStore& sessions,
                 std::int64_t chatId);

// Регистрирует команды-ярлыки (/item, /spell, ...): поиск сразу в одной
// категории, та же механика страниц и карточек, что и у /search.
void registerAliases(CommandBus& bus, TgBot::Bot& tg, SessionStore& sessions,
                     const repository::Catalog& cat);

// Показывает результаты поиска по запросу (вызывается из текстового
// обработчика при ожидании поискового запроса).
void showSearchResults(TgBot::Bot& tg, SessionStore& sessions,
                       const repository::Catalog& cat, std::int64_t chatId,
                       const std::string& query);

// Карточка справочника по коду категории и id ("items"/"spells"/…), та же,
// что открывается колбэком wiki:card — но без кнопки «К списку»: пакетные
// чужие экраны (описания предметов/заклинаний/артефактов) заканчиваются
// обычным текстом. Вызывается из bot/character.cpp (экраны разделов).
void sendEntityCard(TgBot::Bot& tg, const repository::Catalog& cat,
                    std::int64_t chatId, const std::string& code, int id);

}  // namespace bot::wiki
