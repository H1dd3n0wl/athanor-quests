#include "BotApp.hpp"

#include "artifacts.hpp"
#include "assets.hpp"
#include "character.hpp"
#include "init_db.hpp"
#include "inventory.hpp"
#include "keyboards.hpp"
#include "portals.hpp"
#include "training.hpp"
#include "wiki.hpp"
#include "views/sheet_view.hpp"
#include "utils/logger.hpp"

#include <csignal>
#include <iostream>
#include <string>

namespace bot {

namespace {

// Тексты кнопок reply-меню (дубль в keyboards.hpp — там разметка,
// здесь — обработка нажатий).
constexpr const char* kMenuCharacter = "Персонаж";
constexpr const char* kMenuInventory = "Инвентарь";
constexpr const char* kMenuWiki = "Справочник";
constexpr const char* kMenuTravel = "Путешествие";
// Reply-меню активного персонажа.
constexpr const char* kMenuSkills = "Навыки";
constexpr const char* kMenuSpells = "Заклинания";
constexpr const char* kMenuEquipment = "Экипировка";
constexpr const char* kMenuArtifacts = "Артефакты";
// Экран навыков.
constexpr const char* kMenuTraining = "Обучение";
constexpr const char* kMenuBack = "Назад";

}  // namespace

BotApp::BotApp(const app::Config& cfg)
    : dsn_(cfg.pgDsn),
      conn_(connect_or_throw(dsn_)),
      // Работаем с готовой БД: конвейер подготовки prepared-CSV боту не нужен.
      dao_(conn_),
      characters_(dao_, cat_),
      training_(dao_, cat_),
      equipment_(dao_, cat_),
      artifacts_(dao_, cat_),
      travel_(dao_, cat_, characters_),
      tg_(cfg.botToken),
      bus_(tg_) {
    // Схема: V1 только на пустой базе (не идемпотентна), V2–V7 повторяемы.
    {
        // Применение V1 — вне блока nontransaction: pqxx не разрешает
        // открывать work, пока живёт другой объект транзакции.
        bool schema_present = false;
        {
            pqxx::nontransaction tx(conn_);
            schema_present =
                tx.exec("SELECT to_regclass('public.world') IS NOT NULL")[0][0]
                    .as<bool>();
        }
        if (!schema_present)
            apply_migration(conn_,
                            cfg.migrationsDir + "/V1__initial_schema.sql");
    }
    apply_migration(conn_, cfg.migrationsDir + "/V2__game_state.sql");
    apply_migration(conn_, cfg.migrationsDir + "/V3__character_ext.sql");
    apply_migration(conn_, cfg.migrationsDir + "/V4__skill_training.sql");
    apply_migration(conn_, cfg.migrationsDir + "/V5__item_equipment.sql");
    apply_migration(conn_, cfg.migrationsDir + "/V6__world_portals.sql");
    apply_migration(conn_, cfg.migrationsDir + "/V7__free_notes.sql");

    cat_ = repository::loadCatalog(conn_);

    std::cout << "Справочники загружены: " << cat_.items.size()
              << " предметов, " << cat_.skills.size() << " навыков, "
              << cat_.spells.size() << " заклинаний.\n";

    registerHandlers();
    // Реакция на обрыв соединения с БД (рестарт postgres и т.п.): шина зовёт
    // переподключение и сообщает пользователю результат.
    bus_.onBrokenConnection([this] { return reconnectDb(); });
    wiki::registerWiki(bus_, tg_, sessions_, cat_);
    wiki::registerAliases(bus_, tg_, sessions_, cat_);
    chars::registerCharacter(bus_, tg_, sessions_, characters_, dao_, cat_);
    train::registerTraining(bus_, tg_, sessions_, characters_, training_, cat_);
    assets::registerAssets(bus_, tg_, characters_, cat_);
    inv::registerInventory(bus_, tg_, sessions_, characters_, equipment_, cat_);
    af::registerArtifacts(bus_, tg_, characters_, artifacts_, cat_);
    tp::registerPortals(bus_, tg_, characters_, travel_, cat_);
}

void BotApp::run() {
    TgBot::TgLongPoll longPoll(tg_);
    const TgBot::User::Ptr me = tg_.getApi().getMe();
    std::cout << "Бот @" << me->username.value_or("?")
              << " запущен (long polling, остановка — Ctrl+C)\n";
    // startLoop: SIGINT/SIGTERM штатно останавливают цикл; ошибки
    // поллинга (сеть, логические ответы Telegram) логируем и продолжаем —
    // одиночный сбой не убивает бота.
    longPoll.startLoop(
        [](const std::exception& e) {
            utils::log_error(std::string("Ошибка long polling: ") + e.what());
        },
        {SIGINT, SIGTERM});
    std::cout << "Остановлено.\n";
    std::cout.flush();
}

bool BotApp::reconnectDb() {
    // Вызывается только после pqxx::broken_connection: подменяем соединение
    // новым (move-assignment закрывает старое; конструктор pqxx поднимает
    // соединение сразу и бросает при ошибке). Объект conn_ при этом
    // сохраняет идентичность — ссылки DAO и сервисов остаются валидными.
    try {
        conn_ = pqxx::connection(dsn_);
        utils::log_info("Соединение с БД восстановлено.");
        return true;
    } catch (const std::exception& e) {
        utils::log_error(std::string("Переподключение к БД не удалось: ") +
                         e.what());
        return false;
    }
}

void BotApp::registerHandlers() {
    bus_.command("start", [this](TgBot::Message::Ptr message) {
        Session& session = sessions_.forUser(message->chat->id);
        session.screen = Screen::Main;
        session.awaiting = Input::None;
        tg_.getApi().sendMessage(message->chat->id,
                                 "АтанорКвесты: справочник по мирам и трекер "
                                 "персонажа.\n"
                                 "Разделы — кнопками ниже, справочные "
                                 "команды: /help.",
                                 nullptr, nullptr, mainMenuKeyboard());
    });

    bus_.command("help", [this](TgBot::Message::Ptr message) {
        CommandBus::reply(
            tg_, message->chat->id,
            "Справочник: умный поиск /search, ярлыки /item, /spell, /skill, "
            "/creature, /fraction, /horse, /stone, /potion, /artifact.\n"
            "Персонаж: /characters, /newchar, /character, /train, "
            "/resurrect (гибель: −уровень×5 рр).\n"
            "Инвентарь: /inventory, /give, /artifacts, /wallet.\n"
            "Путешествия: /portal — переход в другой мир с 15 уровня "
            "(имущество остаётся).");
    });

    // Текст без команды: кнопка текущего reply-меню (маршрутизация по
    // Session::screen: главное → меню персонажа → экран навыков), ответ на
    // «ожидание ввода» или ответ-заглушка.
    bus_.onText([this](TgBot::Message::Ptr message) {
        Session& session = sessions_.forUser(message->chat->id);
        if (session.awaiting == Input::SearchQuery) {
            wiki::showSearchResults(tg_, sessions_, cat_, message->chat->id,
                                    message->text.value_or(""));
            return;
        }
        if (session.awaiting == Input::CharName) {
            chars::handleNameInput(tg_, sessions_, cat_, message);
            return;
        }
        if (session.awaiting == Input::TrainQuery) {
            train::handleTrainQueryInput(tg_, sessions_, cat_, message);
            return;
        }
        if (session.awaiting == Input::InventoryNote) {
            inv::handleNoteInput(tg_, sessions_, dao_, characters_, cat_,
                                 message);
            return;
        }
        if (session.awaiting != Input::None) {
            CommandBus::reply(tg_, message->chat->id,
                              "Ожидание ввода ещё не подключено.");
            return;
        }

        const std::int64_t chatId = message->chat->id;
        const std::string text = message->text.value_or("");

        // --- Reply-меню активного персонажа (Screen::CharacterMenu) -----
        if (session.screen == Screen::CharacterMenu) {
            if (text == kMenuSkills) {
                // Сводка по навыкам; reply-меню меняется на
                // [Обучение]/[Назад] (Screen::SkillsMenu).
                chars::showSkillsSummary(tg_, sessions_, characters_, cat_,
                                         chatId);
                return;
            }
            if (text == kMenuSpells) {
                chars::showSpellsList(tg_, characters_, cat_, chatId);
                return;
            }
            if (text == kMenuEquipment) {
                chars::showEquipmentList(tg_, characters_, cat_, chatId);
                return;
            }
            if (text == kMenuArtifacts) {
                chars::showArtifactsList(tg_, characters_, cat_, chatId);
                return;
            }
            if (text == kMenuBack) {
                session.screen = Screen::Main;
                CommandBus::reply(tg_, chatId, "Главное меню.",
                                  mainMenuKeyboard());
                return;
            }
        }

        // --- Экран навыков (Screen::SkillsMenu) --------------------------
        if (session.screen == Screen::SkillsMenu) {
            if (text == kMenuTraining) {
                // Общий поток обучения — как /train (ожидание названия).
                train::startTraining(tg_, sessions_, chatId);
                return;
            }
            if (text == kMenuBack) {
                // Возврат в предыдущее меню — меню персонажа.
                session.screen = Screen::CharacterMenu;
                CommandBus::reply(tg_, chatId, "Меню персонажа.",
                                  characterMenuKeyboard());
                return;
            }
        }

        // --- Главное reply-меню ------------------------------------------
        if (text == kMenuWiki) {
            CommandBus::reply(tg_, chatId,
                              "Справочник: /search — умный поиск по всем "
                              "разделам, или команда-ярлык (см. /help).");
        } else if (text == kMenuCharacter) {
            chars::showCharacterList(tg_, dao_, characters_, cat_, chatId,
                                     "");
        } else if (text == kMenuInventory) {
            inv::showInventoryText(tg_, dao_, characters_, cat_, chatId);
        } else if (text == kMenuTravel) {
            tp::showPortalList(tg_, characters_, travel_, cat_, chatId);
        } else {
            CommandBus::reply(tg_, chatId, "Не понял команду. Нажмите /help.");
        }
    });
}

}  // namespace bot
