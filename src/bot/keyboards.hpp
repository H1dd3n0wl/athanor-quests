#pragma once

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

// Главное меню: три раздела бота. Тексты кнопок дублируются в
// BotApp::routeMainMenu (там же — обработка нажатий).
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
