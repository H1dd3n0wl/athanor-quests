#pragma once

#include "CommandBus.hpp"
#include "Config.hpp"
#include "SessionStore.hpp"
#include "ArtifactService.hpp"
#include "CharacterService.hpp"
#include "EquipmentService.hpp"
#include "TrainingService.hpp"
#include "TravelService.hpp"
#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"

#include <tgbot/tgbot.h>

#include <pqxx/pqxx>

namespace bot {

// Точка сборки Telegram-бота: владеет соединением БД, справочником в RAM,
// игровыми сервисами, хранилищем сессий и шиной команд/колбэков; крутит long
// polling. Обработчики синхронные: соединение pqxx непотокобезопасно, а
// асинхронные колбэки tgbot-cpp не используем.
class BotApp {
public:
    explicit BotApp(const app::Config& cfg);

    // Долгий поллинг; возвращается только при остановке процесса.
    void run();

private:
    // Регистрация обработчиков (команды, кнопки меню, колбэки).
    void registerHandlers();

    // Переподключение к БД: заменяет conn_ новым соединением по сохранённому
    // DSN (объект сохраняет идентичность — ссылки DAO/сервисов валидны).
    // Вызывается шиной при pqxx::broken_connection. Справочники в RAM не
    // перезагружаются — это справочные данные, они не меняются при обрыве.
    // false — восстановить не удалось.
    bool reconnectDb();

    std::string dsn_;  // conn-строка для переподключения
    pqxx::connection conn_;
    repository::Catalog cat_;  // справочники в RAM (загружаются после conn_)
    repository::CharacterDao dao_;
    game::CharacterService characters_;
    game::TrainingService training_;
    game::EquipmentService equipment_;
    game::ArtifactService artifacts_;
    // Портал между измерениями: держит DAO, справочник и CharacterService,
    // чтобы после перехода перечитать лист уже в новом мире.
    game::TravelService travel_;
    TgBot::Bot tg_;
    SessionStore sessions_;
    CommandBus bus_;
};

}  // namespace bot
