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

// Главное меню: три раздела бота. Тексты кнопок дублируются константами
// kMenu* в BotApp.cpp, там же — обработка нажатий.
inline std::shared_ptr<TgBot::ReplyKeyboardMarkup> mainMenuKeyboard() {
    auto kb = std::make_shared<TgBot::ReplyKeyboardMarkup>();
    kb->resizeKeyboard = true;
    kb->keyboard = {
        {detail::kbButton("Справочник")},
        {detail::kbButton("Персонаж")},
        {detail::kbButton("Инвентарь")},
    };
    return kb;
}

}  // namespace bot
