#include "BotApp.hpp"

#include "artifacts.hpp"
#include "assets.hpp"
#include "character.hpp"
#include "init_db.hpp"
#include "inventory.hpp"
#include "keyboards.hpp"
#include "portals.hpp"
#include "training.hpp"
#include "text_router.hpp"
#include "wiki.hpp"
#include "views/sheet_view.hpp"
#include "utils/logger.hpp"

#include <csignal>
#include <iostream>
#include <string>

namespace bot {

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

    // Текст без команды (кнопки reply-меню и ответы на «ожидание ввода») —
    // общий маршрутизатор: бот и симулятор нажатий (src/sim_main.cpp)
    // проходят один и тот же код (src/bot/text_router.*).
    bus_.onText([this](TgBot::Message::Ptr message) {
        handleMenuText(tg_, sessions_, characters_, travel_, dao_, cat_,
                       message);
    });
}

}  // namespace bot
