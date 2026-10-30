#include "text_router.hpp"

#include "keyboards.hpp"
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
constexpr const char* kMenuSkills = "Навыки";
constexpr const char* kMenuSpells = "Заклинания";
constexpr const char* kMenuEquipment = "Экипировка";
constexpr const char* kMenuArtifacts = "Артефакты";
constexpr const char* kMenuTraining = "Обучение";
constexpr const char* kMenuBack = "Назад";

}  // namespace

void handleMenuText(TgBot::Bot& tg, SessionStore& sessions,
                    game::CharacterService& chars,
                    game::TravelService& travel,
                    repository::CharacterDao& dao,
                    const repository::Catalog& cat,
                    TgBot::Message::Ptr message) {
    Session& session = sessions.forUser(message->chat->id);
    if (session.awaiting == Input::SearchQuery) {
        wiki::showSearchResults(tg, sessions, cat, message->chat->id,
                                message->text.value_or(""));
        return;
    }
    if (session.awaiting == Input::CharName) {
        chars::handleNameInput(tg, sessions, cat, message);
        return;
    }
    if (session.awaiting == Input::TrainQuery) {
        train::handleTrainQueryInput(tg, sessions, cat, message);
        return;
    }
    if (session.awaiting == Input::InventoryNote) {
        inv::handleNoteInput(tg, sessions, dao, chars, cat, message);
        return;
    }
    if (session.awaiting != Input::None) {
        CommandBus::reply(tg, message->chat->id,
                          "Ожидание ввода ещё не подключено.");
        return;
    }

    const std::int64_t chatId = message->chat->id;
    const std::string text = message->text.value_or("");

    // --- Reply-меню активного персонажа (Screen::CharacterMenu) ---------
    if (session.screen == Screen::CharacterMenu) {
        if (text == kMenuSkills) {
            // Сводка по навыкам; reply-меню меняется на
            // [Обучение]/[Назад] (Screen::SkillsMenu).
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

    // --- Экран навыков (Screen::SkillsMenu) -----------------------------
    if (session.screen == Screen::SkillsMenu) {
        if (text == kMenuTraining) {
            // Общий поток обучения — как /train (ожидание названия).
            train::startTraining(tg, sessions, chatId);
            return;
        }
        if (text == kMenuBack) {
            // Возврат в предыдущее меню — меню персонажа.
            session.screen = Screen::CharacterMenu;
            CommandBus::reply(tg, chatId, "Меню персонажа.",
                              characterMenuKeyboard());
            return;
        }
    }

    // --- Главное reply-меню ---------------------------------------------
    // Кнопки вложенных меню, пришедшие при screen=Main, — штатный случай
    // после рестарта бота: сессия сброшена (экран Main), а reply-клавиатура
    // у клиента осталась прежней. Маршрутизируем их по содержимому, чтобы
    // старые кнопки не выглядели «сломанными».
    const bool hasChar = static_cast<bool>(chars.activeSheet(chatId));
    if (text == kMenuWiki) {
        CommandBus::reply(tg, chatId,
                          "Справочник: /search — умный поиск по всем "
                          "разделам, или команда-ярлык (см. /help).");
    } else if (text == kMenuCharacter) {
        chars::showCharacterList(tg, dao, chars, cat, chatId, "");
    } else if (text == kMenuInventory) {
        inv::showInventoryText(tg, dao, chars, cat, chatId);
    } else if (text == kMenuTravel) {
        tp::showPortalList(tg, chars, travel, cat, chatId);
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
        // «Назад» из главного меню — повтор главного меню: reply-меню
        // синхронизируется с тем, что осталось у клиента.
        session.screen = Screen::Main;
        CommandBus::reply(tg, chatId, "Вы в главном меню.", mainMenuKeyboard());
    } else {
        CommandBus::reply(tg, chatId,
                          "Не понял. Разделы — кнопками, команды — /help; "
                          "новое меню после перезапуска бота — кнопкой "
                          "/start.");
    }
}

}  // namespace bot
