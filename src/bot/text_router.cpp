#include "text_router.hpp"

#include "help_text.hpp"
#include "keyboards.hpp"

#include <algorithm>
#include <iterator>
#include "training.hpp"
#include "character.hpp"
#include "inventory.hpp"
#include "portals.hpp"
#include "wiki.hpp"

namespace bot {

namespace {

// Тексты кнопок reply-меню (реплика keyboards.hpp — там разметка,
// здесь обработка нажатий).
constexpr const char* kMenuCharacter = "Персонаж";
constexpr const char* kMenuInventory = "Инвентарь";
constexpr const char* kMenuWiki = "Справочник";
constexpr const char* kMenuTravel = "Путешествие";
constexpr const char* kMenuAthanor = "Атанор";
constexpr const char* kMenuPseudonor = "Псевдонор";
constexpr const char* kMenuSkills = "Навыки";
constexpr const char* kMenuSpells = "Заклинания";
constexpr const char* kMenuEquipment = "Экипировка";
constexpr const char* kMenuArtifacts = "Артефакты";
constexpr const char* kMenuTraining = "Обучение";
constexpr const char* kMenuBack = "Назад";
constexpr const char* kMenuHelp = "Помощь";

// Все тексты кнопок reply-клавиатур: используются при проверке
// идемпотентности (см. handleMenuText).
const char* const kMenuButtons[] = {
    kMenuCharacter, kMenuInventory, kMenuWiki,     kMenuTravel,
    kMenuAthanor,   kMenuPseudonor, kMenuSkills,   kMenuSpells,
    kMenuEquipment, kMenuArtifacts, kMenuTraining, kMenuBack,
    kMenuHelp,
};

}  // namespace

// [Назад] в ЛЮБОМ сценарии возвращает в главное меню и сбрасывает
// состояние диалога: экран, ожидания ввода, черновики создания,
// путешествия, выбор категории поиска и обучения.
void gotoMainMenu(Session& session) {
    session.screen = Screen::Main;
    session.awaiting = Input::None;
    session.newCharName.clear();
    session.newCharWorldId = 0;
    session.trainSkillId = 0;
    session.searchCategory.clear();
    session.lastQuery.clear();
    session.travelWorldId = 0;
    session.travelQuery.clear();
}

void handleMenuText(TgBot::Bot& tg, SessionStore& sessions,
                    game::CharacterService& chars,
                    game::TravelService& travel,
                    repository::CharacterDao& dao,
                    const repository::Catalog& cat,
                    TgBot::Message::Ptr message) {
    Session& session = sessions.forUser(message->chat->id);
    const std::int64_t chatId = message->chat->id;
    const std::string text = message->text.value_or("");

    // Кнопки reply-меню отрабатывают идемпотентно: текст всегда навигация,
    // а не ввод данных (иначе повторное нажатие [Обучение] во время
    // ожидания названия навыка уходило в поиск по справочнику). Активное
    // ожидание ввода кнопка отменяет: /search, имя персонажа, обучение и
    // заметка — всё продолжится заново повторным нажатием источника.
    const bool menuButton =
        std::find_if(std::begin(kMenuButtons), std::end(kMenuButtons),
                     [&text](const char* title) {
                         return text == title;
                     }) != std::end(kMenuButtons);
    if (menuButton) session.awaiting = Input::None;

    if (!menuButton && session.awaiting == Input::SearchQuery) {
        wiki::showSearchResults(tg, sessions, cat, chatId, text);
        return;
    }
    if (!menuButton && session.awaiting == Input::CharName) {
        chars::handleNameInput(tg, sessions, cat, message);
        return;
    }
    if (!menuButton && session.awaiting == Input::TrainQuery) {
        train::handleTrainQueryInput(tg, sessions, cat, message);
        return;
    }
    if (!menuButton && session.awaiting == Input::InventoryNote) {
        inv::handleNoteInput(tg, sessions, dao, chars, message);
        return;
    }
    if (!menuButton && session.awaiting == Input::FractionQuery) {
        tp::handleFractionQueryInput(tg, sessions, chars, travel, cat, chatId,
                                     text);
        return;
    }
    if (!menuButton && session.awaiting != Input::None) {
        CommandBus::reply(tg, chatId,
                          "Ожидание ввода ещё не подключено.");
        return;
    }

    // --- [Помощь] -------------------------------------------------------
    // Кнопка главного меню (дрессируется и по тексту из любого экрана,
    // как команда /help) — единый текст из help_text.
    if (text == kMenuHelp) {
        CommandBus::reply(tg, chatId, help::text());
        return;
    }

    // --- Reply-меню активного персонажа (Screen::CharacterMenu) ---------
    if (session.screen == Screen::CharacterMenu) {
        if (text == kMenuSkills) {
            // Сводка по навыкам (одно сообщение, inline-клавиатура навыков
            // на нём); reply-меню не меняется (Screen::SkillsMenu).
            chars::showSkillsSummary(tg, sessions, chars, cat, chatId);
            return;
        }
        if (text == kMenuSpells) {
            chars::showSpellsList(tg, chars, cat, chatId);
            return;
        }
        if (text == kMenuEquipment) {
            chars::showEquipmentList(tg, chars, cat, chatId);
            return;
        }
        if (text == kMenuArtifacts) {
            chars::showArtifactsList(tg, chars, cat, chatId);
            return;
        }
        if (text == kMenuBack) {
            session.screen = Screen::Main;
            CommandBus::reply(tg, chatId, "Главное меню.",
                              mainMenuKeyboard());
            return;
        }
    }

    // --- Экран путешествия (Screen::TravelMenu) --------------------------
    // Выбор измерения задаёт область поиска фракций; отказы (портал
    // закрыт) не сбрасывают меню — можно выбрать другое измерение.
    if (session.screen == Screen::TravelMenu) {
        if (text == kMenuAthanor || text == kMenuPseudonor) {
            tp::startFractionSearch(tg, sessions, chars, travel, cat, chatId,
                                    text);
            return;
        }
    }

    // --- Экран навыков (Screen::SkillsMenu) -----------------------------
    if (session.screen == Screen::SkillsMenu) {
        if (text == kMenuTraining) {
            // Общий поток обучения — как /train (ожидание названия).
            train::startTraining(tg, sessions, chatId);
            return;
        }
    }
    // [Назад] в любом экране (CharacterMenu/SkillsMenu/…): главное меню
    // со сбросом состояния (см. gotoMainMenu).
    if (text == kMenuBack) {
        gotoMainMenu(session);
        CommandBus::reply(tg, chatId, "Главное меню.", mainMenuKeyboard());
        return;
    }

    // --- Главное reply-меню ---------------------------------------------
    // Кнопки вложенных меню, пришедшие при screen=Main, — штатный случай
    // после рестарта бота: сессия сброшена (экран Main), а reply-клавиатура
    // у клиента осталась прежней. Маршрутизируем их по содержимому, чтобы
    // старые кнопки не выглядели «сломанными».
    const bool hasChar = static_cast<bool>(chars.activeSheet(chatId));
    if (text == kMenuWiki) {
        // Кнопка сам открывает флоу поиска (то же, что /search): ожидание
        // запроса → сгруппированные результаты с inline-карточками.
        wiki::startSearch(tg, sessions, chatId);
    } else if (text == kMenuCharacter) {
        chars::showCharacterList(tg, dao, chars, cat, chatId, "");
    } else if (text == kMenuInventory) {
        inv::showInventoryText(tg, dao, chars, cat, chatId);
    } else if (text == kMenuTravel) {
        // Выбор измерения: reply-меню [Атанор]/[Псевдонор]/[Назад]
        // (Screen::TravelMenu), затем поиск фракций выбранного мира.
        tp::showWorldMenu(tg, sessions, chars, cat, chatId);
    } else if (text == kMenuAthanor || text == kMenuPseudonor) {
        // Кнопки измерений при screen=Main — штатный случай после рестарта
        // бота (сессия сброшена, клавиатура у клиента осталась): тот же
        // запуск поиска, что и с экрана TravelMenu.
        tp::startFractionSearch(tg, sessions, chars, travel, cat, chatId,
                                text);
    } else if (text == kMenuSkills && hasChar) {
        // Сводка сама переключает клавиатуру на [Обучение]/[Назад]
        // (Session::screen = SkillsMenu).
        chars::showSkillsSummary(tg, sessions, chars, cat, chatId);
    } else if ((text == kMenuSpells || text == kMenuEquipment ||
                text == kMenuArtifacts) && hasChar) {
        // Эти экраны не меняют reply-клавиатуру, поэтому восстанавливаем
        // screen до меню персонажа: последующий «Назад» сработает верно.
        session.screen = Screen::CharacterMenu;
        if (text == kMenuSpells)
            chars::showSpellsList(tg, chars, cat, chatId);
        else if (text == kMenuEquipment)
            chars::showEquipmentList(tg, chars, cat, chatId);
        else
            chars::showArtifactsList(tg, chars, cat, chatId);
    } else if (text == kMenuTraining && hasChar) {
        // «Обучение» из главного меню при живом персонаже — общий поток /train.
        train::startTraining(tg, sessions, chatId);
    } else if (text == kMenuBack) {
        // «Назад» в главном меню — просто главное меню снова: reply-меню
        // синхронизируется, состояние сбрасывается (gotoMainMenu).
        gotoMainMenu(session);
        CommandBus::reply(tg, chatId, "Главное меню.", mainMenuKeyboard());
    } else {
        CommandBus::reply(tg, chatId,
                          "Не понял. Разделы — кнопками, команды — /help; "
                          "новое меню после перезапуска бота — кнопкой "
                          "/start.");
    }
}

}  // namespace bot
