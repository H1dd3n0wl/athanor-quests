#include "Config.hpp"
#include "BotApp.hpp"

#include <iostream>
#include <stdexcept>

int main() {
    try {
        // Конфигурация: conn-строка и каталог миграций берутся из env
        // (ATHANOR_PG_DSN), путь к tables_config.json инжектится CMake.
        const app::Config cfg = app::configFromEnv();

        // Без токена бот не работает — падаем сразу с понятной ошибкой.
        if (cfg.botToken.empty())
            throw std::runtime_error(
                "не задан ATHANOR_BOT_TOKEN — получите токен у @BotFather "
                "и передайте его через переменную окружения");

        bot::BotApp app(cfg);
        app.run();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Фатальная ошибка: " << e.what() << "\n";
        return 1;
    }
}
