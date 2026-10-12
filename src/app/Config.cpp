#include "Config.hpp"

#include <cstdlib>

namespace app {

namespace {

std::string env_or(const char* name, const std::string& def) {
    const char* value = std::getenv(name);
    return (value != nullptr && *value != '\0') ? value : def;
}

}  // namespace

Config configFromEnv() {
    Config config;
    config.pgDsn = env_or(
        "ATHANOR_PG_DSN",
        "host=localhost dbname=aq_db user=postgres password=123");
    config.migrationsDir =
        env_or("ATHANOR_MIGRATIONS_DIR",
               std::string(ATHANOR_PROJECT_ROOT) + "/database/migrations");
    config.botToken = env_or("ATHANOR_BOT_TOKEN", "");
    return config;
}

}  // namespace app