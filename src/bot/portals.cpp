#include "portals.hpp"

#include "character.hpp"
#include "keyboards.hpp"
#include "views/catalog_views.hpp"
#include "views/sheet_view.hpp"

#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace bot::tp {

namespace {

using LeftBehind = game::TravelService::LeftBehind;

// Конвенция проекта: ходовая валюта Атанора — рр, всех прочих миров — сс
// (+ Легендариум, который тратится только на псевдонорские навыки).
// Дублирует правило CharacterService::worldWallet для текста экрана: сервис
// требует лист, а здесь нужен баланс и того мира, где персонажа нет.
bool isAthanor(const repository::Catalog& cat, int worldId) {
    return views::worldName(cat, worldId) == "Атанор";
}

std::string walletText(const repository::Catalog& cat, int worldId,
                       const model::Character& ch) {
    if (isAthanor(cat, worldId)) return std::to_string(ch.moneyPp) + " рр";
    std::string out = std::to_string(ch.moneyCc) + " сс";
    if (ch.legendariumAmount != 0)
        out += " · " + std::to_string(ch.legendariumAmount) + " L";
    return out;
}

// «3 вещи · 1 артефакт · 2 лошади»; пусто — «ничего».
std::string leftBehindText(const LeftBehind& left) {
    std::vector<std::string> parts;
    if (left.items > 0)
        parts.push_back(views::count(left.items, "вещь", "вещи", "вещей"));
    if (left.artifacts > 0)
        parts.push_back(
            views::count(left.artifacts, "артефакт", "артефакта", "артефактов"));
    if (left.horses > 0)
        parts.push_back(views::count(left.horses, "лошадь", "лошади", "лошадей"));
    if (parts.empty()) return "ничего";
    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) out += " · ";
        out += parts[i];
    }
    return out;
}

// Экран подтверждения: что останется здесь и что ждёт в другом мире.
void sendConfirm(TgBot::Bot& tg, game::CharacterService& chars,
                 game::TravelService& travel, const repository::Catalog& cat,
                 std::int64_t chatId, int worldId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    const game::TravelService::Status status = travel.check(*sheet, worldId);
    if (status == game::TravelService::Status::UnknownWorld) {
        CommandBus::reply(tg, chatId, "Такого мира нет в справочнике.");
        return;
    }
    if (status == game::TravelService::Status::SameWorld) {
        CommandBus::reply(tg, chatId, "Персонаж уже в этом мире.");
        return;
    }
    if (status == game::TravelService::Status::LevelTooLow) {
        CommandBus::reply(
            tg, chatId,
            "Портал закрыт: право прохода — с " +
                std::to_string(game::TravelService::kPortalLevel) + " уровня.");
        return;
    }

    const model::Character& ch = sheet->character;
    const std::string from = views::worldName(cat, ch.worldId);
    const std::string to = views::worldName(cat, worldId);
    std::ostringstream text;
    text << "🚪 Переход: " << from << " → " << to << "\n\n"
         << "Здесь останется: "
         << leftBehindText(travel.leftBehind(*sheet)) << ".\n"
         << "С собой: навыки, заклинания, мана и очки прокачки.\n"
         << "Деньги не переносятся: " << walletText(cat, ch.worldId, ch)
         << " останутся в " << from << ", в " << to << " — "
         << walletText(cat, worldId, ch) << ".\n"
         << "Вернуться можно тем же порталом.";

    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    keyboard->inlineKeyboard.push_back(
        {cbButton("tp:yes:" + std::to_string(worldId), "🚪 Войти"),
         cbButton("tp:no", "Отмена")});
    tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

}  // namespace

// Список порталов: команда /portal, колбэк tp:list, кнопка «Путешествие».
void showPortalList(TgBot::Bot& tg, game::CharacterService& chars,
                    game::TravelService& travel,
                    const repository::Catalog& cat, std::int64_t chatId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(
            tg, chatId,
            "Активный персонаж не выбран. Список: /characters, создание: "
            "/newchar.");
        return;
    }
    const model::Character& ch = sheet->character;
    std::ostringstream text;
    text << "🚪 Порталы («" << ch.name << "», "
         << views::worldName(cat, ch.worldId) << ")\n";
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();

    if (ch.level < game::TravelService::kPortalLevel) {
        const int remaining = game::TravelService::kPortalLevel - ch.level;
        text << "Уровень " << ch.level << " — портал закрыт.\n"
             << "Право прохода открывается на "
             << game::TravelService::kPortalLevel << " уровне: осталось "
             << views::count(remaining, "уровень", "уровня", "уровней") << ".";
        // Без inline-кнопок: возврат — командой /portal или [Путешествие].
        CommandBus::reply(tg, chatId, text.str());
        return;
    }

    text << "Уровень " << ch.level << " — портал открыт.\nКуда ведём:";
    for (const auto& destination : travel.destinations(*sheet)) {
        text << "\n  · " << destination.name;
        keyboard->inlineKeyboard.push_back(
            {cbButton("tp:go:" + std::to_string(destination.worldId),
                      "→ " + destination.name)});
    }
    text << "\n\nПереход переносит только персонажа: вещи, экипировка, "
            "артефакты и лошади остаются здесь.\n"
            "Навыки, заклинания, мана и очки прокачки — с вами; деньги в "
            "каждом мире свои.";
    // Кнопки — только миры-куда; без «К листу» (ломала сценарий портала).
    if (keyboard->inlineKeyboard.empty()) {
        CommandBus::reply(tg, chatId, text.str());
        return;
    }
    tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

void registerPortals(CommandBus& bus, TgBot::Bot& tg,
                     game::CharacterService& chars,
                     game::TravelService& travel,
                     const repository::Catalog& cat) {
    bus.command("portal", [&tg, &chars, &travel,
                           &cat](TgBot::Message::Ptr message) {
        showPortalList(tg, chars, travel, cat, message->chat->id);
    });

    // Кнопка «🚪 Портал» на листе персонажа.
    bus.callback("tp:list", [&tg, &chars, &travel,
                             &cat](TgBot::CallbackQuery::Ptr query) {
        showPortalList(tg, chars, travel, cat, CommandBus::chatIdOf(query));
    });

    // Выбор мира: показать подтверждение с тем, что останется.
    bus.callback("tp:go:", [&tg, &chars, &travel,
                            &cat](TgBot::CallbackQuery::Ptr query) {
        const std::string& data = query->data.value_or("");
        // "tp:go:" — 6 символов, дальше id мира.
        sendConfirm(tg, chars, travel, cat, CommandBus::chatIdOf(query),
                    std::stoi(data.substr(6)));
    });

    // Подтверждение: переход. Имущество не переносится — лист
    // перечитывается уже в новом мире (TravelService::travel).
    bus.callback("tp:yes:", [&tg, &chars, &travel,
                             &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        // "tp:yes:" — 7 символов, дальше id мира.
        const int worldId = std::stoi(data.substr(7));
        auto sheet = chars.activeSheet(chatId);
        if (!sheet) {
            CommandBus::reply(
                tg, chatId,
                "Активный персонаж не выбран. Список: /characters.");
            return;
        }
        const std::string from = views::worldName(cat, sheet->character.worldId);
        const std::string to = views::worldName(cat, worldId);
        const auto left = travel.leftBehind(*sheet);
        switch (travel.travel(*sheet, worldId)) {
            case game::TravelService::Status::Ok:
                break;
            case game::TravelService::Status::LevelTooLow:
                CommandBus::reply(
                    tg, chatId,
                    "Портал закрыт: право прохода — с " +
                        std::to_string(game::TravelService::kPortalLevel) +
                        " уровня.");
                return;
            case game::TravelService::Status::SameWorld:
                CommandBus::reply(tg, chatId,
                                  "Персонаж уже в этом мире.");
                return;
            case game::TravelService::Status::UnknownWorld:
                CommandBus::reply(tg, chatId,
                                  "Такого мира нет в справочнике.");
                return;
        }

        std::ostringstream text;
        text << "🚪 Переход выполнен: «" << sheet->character.name
             << "» теперь в " << to << ".\n\n"
             << "Здесь: " << leftBehindText(travel.leftBehind(*sheet)) << ".\n"
             << "В " << from << " осталось: " << leftBehindText(left) << ".";
        CommandBus::reply(tg, chatId, text.str());
        // Лист уже в новом мире — показываем его с кнопками разделов.
        chars::sendSheet(tg, chars, cat, chatId);
    });

    // Отмена — назад к списку миров.
    bus.callback("tp:no", [&tg, &chars, &travel,
                           &cat](TgBot::CallbackQuery::Ptr query) {
        showPortalList(tg, chars, travel, cat, CommandBus::chatIdOf(query));
    });
}

}  // namespace bot::tp
