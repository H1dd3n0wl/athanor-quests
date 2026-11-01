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

// Список персонажей с выбором активного, удалением и inline-кнопкой
// «➕ Добавить персонажа» (штатный диалог создания). Публичная точка входа:
// команда /characters и кнопка «Персонаж» главного меню.
void showCharacterList(TgBot::Bot& tg, repository::CharacterDao& dao,
                       game::CharacterService& chars,
                       const repository::Catalog& cat, std::int64_t chatId,
                       const std::string& displayName);

// --- Экраны reply-меню активного персонажа (diagrams/prompt.txt) ---------
// Нажатия кнопок [Навыки] [Заклинания] [Экипировка] [Артефакты] в
// reply-меню; вызываются из текстового обработчика BotApp. Экран «Навыки»
// ставит Session::Screen::SkillsMenu (ярлыки Обучение/Назад обрабатываются
// и при этом экране); reply-клавиатура не меняется.
void showSkillsSummary(TgBot::Bot& tg, SessionStore& sessions,
                       game::CharacterService& chars,
                       const repository::Catalog& cat, std::int64_t chatId);
void showSpellsList(TgBot::Bot& tg, game::CharacterService& chars,
                    const repository::Catalog& cat, std::int64_t chatId);
void showEquipmentList(TgBot::Bot& tg, game::CharacterService& chars,
                       const repository::Catalog& cat, std::int64_t chatId);
void showArtifactsList(TgBot::Bot& tg, game::CharacterService& chars,
                       const repository::Catalog& cat, std::int64_t chatId);

}  // namespace bot::chars
