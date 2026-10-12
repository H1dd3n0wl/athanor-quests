#include "BotApp.hpp"

#include "init_db.hpp"

#include <iostream>

namespace bot {

BotApp::BotApp(const app::Config& cfg)
    : conn_(cfg.pgDsn),
      // Схема: V1 только на пустой базе (не идемпотентна), V2–V5 повторяемы.
      // Пайплайн prepared-данных боту не нужен: он работает с готовой БД.
      dao_(conn_),
      characters_(dao_, cat_),
      training_(dao_, cat_),
      equipment_(dao_, cat_),
      tg_(cfg.botToken) {
    {
        pqxx::nontransaction tx(conn_);
        const bool schema_present =
            tx.exec("SELECT to_regclass('public.world') IS NOT NULL")[0][0]
                .as<bool>();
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
}

void BotApp::run() {
    TgBot::TgLongPoll longPoll(tg_);
    const TgBot::User::Ptr me = tg_.getApi().getMe();
    std::cout << "Бот @" << me->username.value_or("?")
              << " запущен (long polling)\n";
    longPoll.start();
}

void BotApp::registerHandlers() {
    // Каркас (задача B2): стартовая заглушка.
    tg_.getEvents().onCommand("start", [this](TgBot::Message::Ptr message) {
        tg_.getApi().sendMessage(
            message->chat->id,
            "АтанорКвесты: справочник по мирам и трекер персонажа.\n"
            "Меню и команды появятся на следующих шагах разработки.");
    });
}

}  // namespace bot
