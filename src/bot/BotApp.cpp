#include "BotApp.hpp"

#include "artifacts.hpp"
#include "assets.hpp"
#include "character.hpp"
#include "init_db.hpp"
#include "inventory.hpp"
#include "keyboards.hpp"
#include "training.hpp"
#include "wiki.hpp"
#include "views/sheet_view.hpp"
#include "utils/logger.hpp"

#include <csignal>
#include <iostream>
#include <string>

namespace bot {

namespace {

// Тексты кнопок главного меню (дубль в keyboards.hpp — там разметка,
// здесь — обработка нажатий).
constexpr const char* kMenuWiki = "Справочник";
constexpr const char* kMenuCharacter = "Персонаж";
constexpr const char* kMenuInventory = "Инвентарь";

}  // namespace

BotApp::BotApp(const app::Config& cfg)
    : conn_(connect_or_throw(cfg.pgDsn)),
      // Схема: V1 только на пустой базе (не идемпотентна), V2–V5 повторяемы.
      // Пайплайн prepared-данных боту не нужен: он работает с готовой БД.
      dao_(conn_),
      characters_(dao_, cat_),
      training_(dao_, cat_),
      equipment_(dao_, cat_),
      artifacts_(dao_, cat_),
      tg_(cfg.botToken),
      bus_(tg_) {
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

    cat_ = repository::loadCatalog(conn_);

    std::cout << "Справочники загружены: " << cat_.items.size()
              << " предметов, " << cat_.skills.size() << " навыков, "
              << cat_.spells.size() << " заклинаний.\n";

    registerHandlers();
    wiki::registerWiki(bus_, tg_, sessions_, cat_);
    wiki::registerAliases(bus_, tg_, sessions_, cat_);
    chars::registerCharacter(bus_, tg_, sessions_, characters_, dao_, cat_);
    train::registerTraining(bus_, tg_, sessions_, characters_, training_, cat_);
    assets::registerAssets(bus_, tg_, characters_, cat_);
    inv::registerInventory(bus_, tg_, characters_, equipment_, cat_);
    af::registerArtifacts(bus_, tg_, characters_, artifacts_, cat_);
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
            "Персонаж: /characters, /newchar, /character, /train.\n"
            "Инвентарь: /inventory, /give, /artifacts, /wallet.");
    });

    // Текст без команды: либо кнопка главного меню, либо заглушка раздела
    // (полноценные экраны появятся с задачами C/D/E).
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
        if (session.awaiting != Input::None) {
            CommandBus::reply(tg_, message->chat->id,
                              "Ожидание ввода ещё не подключено.");
            return;
        }
        if (message->text == kMenuWiki) {
            session.screen = Screen::Wiki;
            CommandBus::reply(tg_, message->chat->id,
                              "Справочник: /search — умный поиск, "
                              "или команда-ярлык (см. /help).");
        } else if (message->text == kMenuCharacter) {
            session.screen = Screen::Character;
            CommandBus::reply(tg_, message->chat->id,
                              "Персонаж: /characters — список, "
                              "/character — лист активного.");
        } else if (message->text == kMenuInventory) {
            session.screen = Screen::Inventory;
            CommandBus::reply(tg_, message->chat->id,
                              "Инвентарь: /inventory — содержимое, "
                              "/artifacts — артефакты.");
        } else {
            CommandBus::reply(tg_, message->chat->id,
                              "Не понял команду. Нажмите /help.");
        }
    });
}

}  // namespace bot
