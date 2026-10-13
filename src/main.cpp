#include "Config.hpp"
#include "BotApp.hpp"
#include "utils/logger.hpp"

#include <stdexcept>

int main() {
    try {
        // Конфигурация: conn-строка БД, каталог миграций и токен бота берутся
        // из переменных окружения (ATHANOR_PG_DSN, ATHANOR_MIGRATIONS_DIR,
        // ATHANOR_BOT_TOKEN).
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
        utils::log_error(std::string("Фатальная ошибка: ") + e.what());
        return 1;
    } catch (...) {
        // Не std-исключение — процесс всё равно завершаем корректно.
        utils::log_error("Фатальная ошибка (не std-исключение)");
        return 1;
    }
}
