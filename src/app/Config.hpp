#pragma once

#include <string>

namespace app {

// Конфигурация приложения из переменных окружения (см. Config.cpp).
struct Config {
    std::string pgDsn;          // ATHANOR_PG_DSN
    std::string migrationsDir;  // ATHANOR_MIGRATIONS_DIR (по умолчанию —
                                // <корень проекта>/database/migrations)
    std::string botToken;       // ATHANOR_BOT_TOKEN (пусто, если не задан)
};

Config configFromEnv();

}  // namespace app