#include "portals.hpp"

#include "CatalogQuery.hpp"
#include "character.hpp"
#include "keyboards.hpp"
#include "views/catalog_views.hpp"
#include "views/sheet_view.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace bot::tp {

namespace {

using LeftBehind = game::TravelService::LeftBehind;

// Строк фракций на странице результатов (как в вики-браузере).
constexpr std::size_t kPageSize = 8;

// Имена измерений на reply-кнопках [Атанор]/[Псевдонор]: дублируют
// keyboards.hpp (travelMenuKeyboard) и text_router.cpp (kMenuAthanor/
// kMenuPseudonor) — здесь по ним резолвится id мира.
constexpr const char* kAthanor = "Атанор";
constexpr const char* kPseudonor = "Псевдонор";

// Конвенция проекта: ходовая валюта Атанора — рр, всех прочих миров — сс
// (+ Легендариум, который тратится только на псевдонорские навыки).
// Дублирует правило CharacterService::worldWallet для текста экрана: сервис
// требует лист, а здесь нужен баланс и того мира, где персонажа нет.
bool isAthanor(const repository::Catalog& cat, int worldId) {
    return views::worldName(cat, worldId) == kAthanor;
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

// id мира по имени кнопки. Кнопки фиксированы, справочник — источник
// истины: мира нет — переход недоступен (UI-гвард до всякого сервиса).
std::optional<int> worldIdByName(const repository::Catalog& cat,
                                 const std::string& name) {
    for (const model::World& world : cat.worlds)
        if (world.name == name) return world.id;
    return std::nullopt;
}

// Единый текст отказа портала (чужой мир ниже порога).
void replyPortalClosed(TgBot::Bot& tg, std::int64_t chatId, int level) {
    const int remaining = game::TravelService::kPortalLevel - level;
    CommandBus::reply(
        tg, chatId,
        "Портал закрыт: право прохода — с " +
            std::to_string(game::TravelService::kPortalLevel) + " уровня: " +
            "осталось " +
            views::count(remaining, "уровень", "уровня", "уровней") + ".");
}

// Единый текст «сессия потеряна» для устаревших кнопок путешествия
// (после рестарта бота диалоги в памяти сбрасываются).
void replyStaleSession(TgBot::Bot& tg, std::int64_t chatId) {
    CommandBus::reply(tg, chatId,
                      "Сессия сброшена: [Путешествие] — начните заново.");
}

// Экран результатов: строки фракций + кнопки выбора + пагинация.
// Пересчитывается из Session::travelQuery/travelWorldId — страницы не
// хранят указатели на Catalog, а «Отмена» возвращается к странице 0.
void sendFractionPage(TgBot::Bot& tg, SessionStore& sessions,
                      const repository::Catalog& cat, std::int64_t chatId,
                      std::size_t page) {
    const Session& session = sessions.forUser(chatId);
    const std::vector<const model::Fraction*> found =
        game::findFractions(cat, session.travelQuery, session.travelWorldId);
    const std::string world = views::worldName(cat, session.travelWorldId);

    std::vector<std::string> lines;
    for (const model::Fraction* fraction : found)
        lines.push_back(views::fractionLine(cat, *fraction));
    CommandBus::reply(tg, chatId,
                      views::listPage("Фракции (" + world + ")", lines, page,
                                      kPageSize));

    const std::size_t total =
        lines.empty() ? 1 : (lines.size() + kPageSize - 1) / kPageSize;
    const std::size_t current = std::min(page, total - 1);

    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    // Кнопки выбора текущей страницы (по строке списка).
    std::vector<std::shared_ptr<TgBot::InlineKeyboardButton>> row;
    for (std::size_t i = current * kPageSize;
         i < std::min(lines.size(), (current + 1) * kPageSize); ++i) {
        row.push_back(cbButton("tp:frac:" + std::to_string(found[i]->id),
                               lines[i]));
        if (row.size() == 2) {
            keyboard->inlineKeyboard.push_back(row);
            row.clear();
        }
    }
    if (!row.empty()) keyboard->inlineKeyboard.push_back(row);
    // Навигация; кнопка-счётчик шлёт "tp:page:" без аргумента — нажатие
    // лишь снимает «часики» (обработчик пустой строки аргумента).
    if (total > 1) {
        std::vector<std::shared_ptr<TgBot::InlineKeyboardButton>> nav;
        if (current > 0)
            nav.push_back(cbButton("tp:page:" + std::to_string(current - 1),
                                   "◀️"));
        nav.push_back(cbButton("tp:page:",
                               std::to_string(current + 1) + "/" +
                                   std::to_string(total)));
        if (current + 1 < total)
            nav.push_back(cbButton("tp:page:" + std::to_string(current + 1),
                                   "▶️"));
        keyboard->inlineKeyboard.push_back(nav);
    }
    tg.getApi().sendMessage(chatId, "Выберите фракцию для перехода:", nullptr,
                            nullptr, keyboard);
}

// Экран подтверждения: карточка фракции + сводка перехода. Свой мир —
// смена страны (имущество и деньги остаются с вами), чужой — портал
// (что останется здесь, как разложены деньги).
void sendConfirm(TgBot::Bot& tg, game::CharacterService& chars,
                 game::TravelService& travel, const repository::Catalog& cat,
                 std::int64_t chatId, int worldId, int fractionId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    const model::Fraction* fraction =
        repository::byId(cat.fractions, cat.fractionIdx, fractionId);
    // Устаревшая кнопка или фракция из другого измерения: поиск ограничен
    // выбранным миром, так что расхождение — нештатный ввод.
    if (!fraction || fraction->worldId != worldId) {
        CommandBus::reply(tg, chatId,
                          "Фракция не найдена в выбранном измерении.");
        return;
    }
    switch (travel.check(*sheet, worldId, fractionId)) {
        case game::TravelService::Status::Ok:
            break;
        case game::TravelService::Status::SameFraction:
            CommandBus::reply(tg, chatId,
                              "Персонаж уже во фракции «" + fraction->name +
                                  "».");
            return;
        case game::TravelService::Status::LevelTooLow:
            replyPortalClosed(tg, chatId, sheet->character.level);
            return;
        default:
            // UnknownWorld/FractionMismatch: UI не порождает — одна
            // нейтральная строка на недоверенный ввод callback-данных.
            CommandBus::reply(tg, chatId, "Переход сейчас недоступен.");
            return;
    }

    const model::Character& ch = sheet->character;
    std::ostringstream text;
    text << views::fractionCard(cat, *fraction) << "\n──────────────\n";
    if (worldId == ch.worldId) {
        text << "🚪 Переход внутри мира «" << views::worldName(cat, worldId)
             << "»: фракция станет «" << fraction->name << "».\n"
             << "Имущество, снаряжение и деньги остаются с вами.";
    } else {
        const std::string from = views::worldName(cat, ch.worldId);
        const std::string to = views::worldName(cat, worldId);
        text << "🚪 Переход: " << from << " → " << to << "\n\n"
             << "Здесь останется: "
             << leftBehindText(travel.leftBehind(*sheet)) << ".\n"
             << "С собой: навыки, заклинания, мана и очки прокачки.\n"
             << "Деньги не переносятся: " << walletText(cat, ch.worldId, ch)
             << " останутся в прежнем мире (" << from << "), в новом ("
             << to << ") — " << walletText(cat, worldId, ch) << ".\n"
             << "Вернуться можно тем же порталом.";
    }

    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    keyboard->inlineKeyboard.push_back(
        {cbButton("tp:yes:" + std::to_string(worldId) + ":" +
                      std::to_string(fractionId),
                  "🚪 Войти"),
         cbButton("tp:no", "Отмена")});
    tg.getApi().sendMessage(chatId, views::truncate(text.str(), 4000), nullptr,
                            nullptr, keyboard);
}

}  // namespace

// Выбор измерения: reply-меню меняется на [Атанор]/[Псевдонор]/[Назад].
void showWorldMenu(TgBot::Bot& tg, SessionStore& sessions,
                   game::CharacterService& chars,
                   const repository::Catalog& cat, std::int64_t chatId) {
    if (!chars.activeSheet(chatId)) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters, "
                          "создание: /newchar.");
        return;
    }
    Session& session = sessions.forUser(chatId);
    session.screen = Screen::TravelMenu;
    session.awaiting = Input::None;
    session.travelWorldId = 0;
    session.travelQuery.clear();
    CommandBus::reply(tg, chatId,
                      "🚪 Путешествие — выберите измерение. Переход к стране "
                      "своего мира доступен всегда, в другое измерение — "
                      "порталом с 15 уровня.",
                      travelMenuKeyboard());
}

// Измерение выбрано: проверка порога (только чужой мир) и ожидание
// запроса по фракциям этого мира.
void startFractionSearch(TgBot::Bot& tg, SessionStore& sessions,
                         game::CharacterService& chars,
                         game::TravelService& travel,
                         const repository::Catalog& cat,
                         std::int64_t chatId, const std::string& worldName) {
    const std::optional<int> worldId = worldIdByName(cat, worldName);
    if (!worldId) {
        CommandBus::reply(tg, chatId, "Измерение недоступно в справочнике.");
        return;
    }
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    // Отказ не сбрасывает меню измерений: можно выбрать другое.
    switch (travel.checkPortal(*sheet, *worldId)) {
        case game::TravelService::Status::Ok:
            break;
        case game::TravelService::Status::LevelTooLow:
            replyPortalClosed(tg, chatId, sheet->character.level);
            return;
        default:  // UnknownWorld отсечён резолвом по имени
            CommandBus::reply(tg, chatId,
                              "Измерение недоступно в справочнике.");
            return;
    }

    Session& session = sessions.forUser(chatId);
    session.travelWorldId = *worldId;
    session.travelQuery.clear();
    session.awaiting = Input::FractionQuery;
    CommandBus::reply(tg, chatId,
                      "🔍 Поиск фракций («" + worldName +
                          "»): введите запрос — часть названия или "
                          "описания.");
}

// Запрос введён: поиск по фракциям выбранного мира.
void handleFractionQueryInput(TgBot::Bot& tg, SessionStore& sessions,
                              game::CharacterService& chars,
                              game::TravelService& travel,
                              const repository::Catalog& cat,
                              std::int64_t chatId, const std::string& text) {
    Session& session = sessions.forUser(chatId);
    if (session.travelWorldId == 0) {
        // Рестарт бота: черновик потерян, ожидание «протухло».
        session.awaiting = Input::None;
        replyStaleSession(tg, chatId);
        return;
    }
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        session.awaiting = Input::None;
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    // Персонаж мог смениться/подрасти — порог перепроверяем.
    switch (travel.checkPortal(*sheet, session.travelWorldId)) {
        case game::TravelService::Status::Ok:
            break;
        case game::TravelService::Status::LevelTooLow:
            session.awaiting = Input::None;
            replyPortalClosed(tg, chatId, sheet->character.level);
            return;
        default:
            session.awaiting = Input::None;
            CommandBus::reply(tg, chatId,
                              "Измерение недоступно в справочнике.");
            return;
    }

    const std::vector<const model::Fraction*> found =
        game::findFractions(cat, text, session.travelWorldId);
    if (found.empty()) {
        // Ожидание сохраняется: игрок вводит другой запрос.
        CommandBus::reply(tg, chatId,
                          "По запросу «" + text +
                              "» фракций не найдено. Введите другой запрос.");
        return;
    }
    session.travelQuery = text;
    session.awaiting = Input::None;
    sendFractionPage(tg, sessions, cat, chatId, 0);
}

void registerPortals(CommandBus& bus, TgBot::Bot& tg, SessionStore& sessions,
                     game::CharacterService& chars,
                     game::TravelService& travel,
                     const repository::Catalog& cat) {
    bus.command("portal", [&tg, &sessions, &chars,
                           &cat](TgBot::Message::Ptr message) {
        showWorldMenu(tg, sessions, chars, cat, message->chat->id);
    });

    // Страница результатов ("tp:page:<n>"; без аргумента — кнопка-счётчик,
    // нажатие лишь снимает «часики»).
    bus.callback("tp:page:", [&tg, &sessions,
                              &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        // "tp:page:" — 8 символов, дальше номер страницы.
        const std::string arg = data.substr(8);
        if (arg.empty()) return;
        const Session& session = sessions.forUser(chatId);
        if (session.travelWorldId == 0) {
            replyStaleSession(tg, chatId);
            return;
        }
        sendFractionPage(tg, sessions, cat, chatId, std::stoul(arg));
    });

    // Выбор фракции: карточка + подтверждение ("tp:frac:<id>").
    bus.callback("tp:frac:", [&tg, &sessions, &chars, &travel,
                              &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        // "tp:frac:" — 8 символов, дальше id фракции.
        const Session& session = sessions.forUser(chatId);
        if (session.travelWorldId == 0) {
            replyStaleSession(tg, chatId);
            return;
        }
        sendConfirm(tg, chars, travel, cat, chatId, session.travelWorldId,
                    std::stoi(data.substr(8)));
    });

    // Подтверждение: переход с записью фракции ("tp:yes:<мир>:<фракция>").
    // Имущество не переносится — лист перечитывается уже в новом месте
    // (TravelService::travel).
    bus.callback("tp:yes:", [&tg, &sessions, &chars, &travel,
                             &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        // "tp:yes:" — 7 символов, дальше "<worldId>:<fractionId>".
        const std::size_t colon = data.find(':', 7);
        if (colon == std::string::npos) return;  // некорректные данные
        const int worldId = std::stoi(data.substr(7, colon - 7));
        const int fractionId = std::stoi(data.substr(colon + 1));

        auto sheet = chars.activeSheet(chatId);
        if (!sheet) {
            CommandBus::reply(tg, chatId,
                              "Активный персонаж не выбран. Список: "
                              "/characters.");
            return;
        }
        const std::string from =
            views::worldName(cat, sheet->character.worldId);
        const std::string to = views::worldName(cat, worldId);
        const LeftBehind left = travel.leftBehind(*sheet);
        const bool crossWorld = worldId != sheet->character.worldId;
        std::string fractionName = "?";
        if (const model::Fraction* fraction = repository::byId(
                cat.fractions, cat.fractionIdx, fractionId))
            fractionName = fraction->name;

        switch (travel.travel(*sheet, worldId, fractionId)) {
            case game::TravelService::Status::Ok:
                break;
            case game::TravelService::Status::LevelTooLow:
                replyPortalClosed(tg, chatId, sheet->character.level);
                return;
            case game::TravelService::Status::SameFraction:
                CommandBus::reply(tg, chatId,
                                  "Персонаж уже во фракции «" + fractionName +
                                      "».");
                return;
            default:
                CommandBus::reply(tg, chatId, "Переход сейчас недоступен.");
                return;
        }

        std::ostringstream text;
        text << "🚪 Переход выполнен: «" << sheet->character.name
             << "» теперь во фракции «" << fractionName << "» (" << to
             << ").";
        if (crossWorld) {
            // Смена измерения: раскладка имущества «здесь/там» (имя мира
            // не склоняется — в кавычках).
            text << "\nЗдесь: "
                 << leftBehindText(travel.leftBehind(*sheet)) << ".\n"
                 << "В прежнем мире («" << from << "») осталось: "
                 << leftBehindText(left) << ".";
        }

        // Сценарий завершён: главное меню и лист уже в новом месте.
        Session& session = sessions.forUser(chatId);
        session.screen = Screen::Main;
        session.awaiting = Input::None;
        session.travelWorldId = 0;
        session.travelQuery.clear();
        CommandBus::reply(tg, chatId, text.str(), mainMenuKeyboard());
        chars::sendSheet(tg, chars, cat, chatId);
    });

    // Отмена — назад к результатам последнего запроса (страница 0);
    // без запроса — просто подсказка, где начать заново.
    bus.callback("tp:no", [&tg, &sessions,
                           &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const Session& session = sessions.forUser(chatId);
        if (session.travelWorldId != 0 && !session.travelQuery.empty()) {
            sendFractionPage(tg, sessions, cat, chatId, 0);
            return;
        }
        CommandBus::reply(tg, chatId,
                          "Поиск отменён: [Путешествие] — начните заново.");
    });
}

}  // namespace bot::tp
