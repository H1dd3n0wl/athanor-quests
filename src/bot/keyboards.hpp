#pragma once

#include "views/catalog_views.hpp"

#include <tgbot/tgbot.h>

#include <memory>
#include <string>
#include <vector>

namespace bot {

namespace detail {

inline std::shared_ptr<TgBot::KeyboardButton> kbButton(const std::string& text) {
    auto button = std::make_shared<TgBot::KeyboardButton>();
    button->text = text;
    return button;
}

}  // namespace detail

// Inline-кнопка: callback-данные + подписываемый текст (обрезается под
// лимит Telegram). Общая для всех экранов бота.
inline std::shared_ptr<TgBot::InlineKeyboardButton> cbButton(
    const std::string& data, const std::string& text) {
    auto button = std::make_shared<TgBot::InlineKeyboardButton>();
    button->text = views::truncate(text, 40);
    button->callbackData = data;
    return button;
}

// Главное reply-меню: четыре раздела (в столбик). Тексты кнопок
// дублируются константами kMenu* в BotApp.cpp, там же — обработка нажатий.
inline std::shared_ptr<TgBot::ReplyKeyboardMarkup> mainMenuKeyboard() {
    auto kb = std::make_shared<TgBot::ReplyKeyboardMarkup>();
    kb->resizeKeyboard = true;
    kb->keyboard = {
        {detail::kbButton("Персонаж")},
        {detail::kbButton("Инвентарь")},
        {detail::kbButton("Справочник")},
        {detail::kbButton("Путешествие")},
    };
    return kb;
}

// Reply-меню активного персонажа (после выбора из списка). Нажатие
// «Назад» возвращает в главное меню.
inline std::shared_ptr<TgBot::ReplyKeyboardMarkup> characterMenuKeyboard() {
    auto kb = std::make_shared<TgBot::ReplyKeyboardMarkup>();
    kb->resizeKeyboard = true;
    kb->keyboard = {
        {detail::kbButton("Навыки")},
        {detail::kbButton("Заклинания")},
        {detail::kbButton("Экипировка")},
        {detail::kbButton("Артефакты")},
        {detail::kbButton("Назад")},
    };
    return kb;
}

// Reply-меню экрана навыков: обучение (общий флоу /train) и возврат
// в меню персонажа. На сводке навыков уходит скрытым сообщением-носителем
// (сразу удаляется) — замена reply-клавиатуры (см. showSkillsSummary).
inline std::shared_ptr<TgBot::ReplyKeyboardMarkup> skillsMenuKeyboard() {
    auto kb = std::make_shared<TgBot::ReplyKeyboardMarkup>();
    kb->resizeKeyboard = true;
    kb->keyboard = {
        {detail::kbButton("Обучение")},
        {detail::kbButton("Назад")},
    };
    return kb;
}


}  // namespace bot
