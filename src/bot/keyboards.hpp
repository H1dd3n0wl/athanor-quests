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

// Главное reply-меню: пять разделов (в столбик). Тексты кнопок
// дублируются константами kMenu* в text_router.cpp, там же — обработка
// нажатий.
inline std::shared_ptr<TgBot::ReplyKeyboardMarkup> mainMenuKeyboard() {
    auto kb = std::make_shared<TgBot::ReplyKeyboardMarkup>();
    kb->resizeKeyboard = true;
    kb->keyboard = {
        {detail::kbButton("Персонаж")},
        {detail::kbButton("Инвентарь")},
        {detail::kbButton("Справочник")},
        {detail::kbButton("Путешествие")},
        {detail::kbButton("Помощь")},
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

// Reply-меню путешествия: выбор измерения задаёт область поиска фракций
// ([Атанор]/[Псевдонор]); «Назад» возвращает в главное меню. Тексты
// дублируются константами kMenuAthanor/kMenuPseudonor в text_router.cpp
// и kAthanor/kPseudonor в portals.cpp (там — резолв id по имени).
inline std::shared_ptr<TgBot::ReplyKeyboardMarkup> travelMenuKeyboard() {
    auto kb = std::make_shared<TgBot::ReplyKeyboardMarkup>();
    kb->resizeKeyboard = true;
    kb->keyboard = {
        {detail::kbButton("Атанор")},
        {detail::kbButton("Псевдонор")},
        {detail::kbButton("Назад")},
    };
    return kb;
}



}  // namespace bot
