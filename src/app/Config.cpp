#include "Config.hpp"

#include <cstdlib>

namespace app {

namespace {

// Значение переменной окружения: отсутствующая переменная и пустая строка
// считаются незаданным значением (возвращается def).
std::string env_or(const char* name, const std::string& def) {
    const char* value = std::getenv(name);
    return (value != nullptr && *value != '\0') ? value : def;
}

}  // namespace

Config configFromEnv() {
    Config config;
    // Дефолтный DSN совпадает с database/validate.sh. Пароль в коде не
    // хранится: его задают переменные окружения libpq (PGPASSWORD, ~/.pgpass)
    // либо полная conn-строка в ATHANOR_PG_DSN.
    config.pgDsn =
        env_or("ATHANOR_PG_DSN", "host=localhost dbname=aq_db user=postgres");
    // ATHANOR_PROJECT_ROOT инжектится CMake (athanor_target_defaults,
    // cmake/Options.cmake) как абсолютный путь к корню репозитория.
    config.migrationsDir =
        env_or("ATHANOR_MIGRATIONS_DIR",
               std::string(ATHANOR_PROJECT_ROOT) + "/database/migrations");
    config.botToken = env_or("ATHANOR_BOT_TOKEN", "");
    return config;
}

}  // namespace app