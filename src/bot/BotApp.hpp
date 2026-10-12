#pragma once

#include "Config.hpp"
#include "CharacterService.hpp"
#include "EquipmentService.hpp"
#include "TrainingService.hpp"
#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"

#include <tgbot/tgbot.h>

#include <pqxx/pqxx>

namespace bot {

// Точка сборки Telegram-бота: владеет соединением БД, справочником в RAM и
// игровыми сервисами; регистрирует обработчики и крутит long polling.
// Обработчики синхронные: соединение pqxx непотокобезопасно, а асинхронные
// колбэки tgbot-cpp не используем.
class BotApp {
public:
    explicit BotApp(const app::Config& cfg);

    // Долгий поллинг; возвращается только при остановке процесса.
    void run();

private:
    // Регистрация обработчиков команд/колбэков (расширяется по мере
    // добавления функций бота).
    void registerHandlers();

    pqxx::connection conn_;
    repository::Catalog cat_;  // справочники в RAM (загружаются после conn_)
    repository::CharacterDao dao_;
    game::CharacterService characters_;
    game::TrainingService training_;
    game::EquipmentService equipment_;
    TgBot::Bot tg_;
};

}  // namespace bot
