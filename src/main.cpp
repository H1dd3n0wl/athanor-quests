#include "Config.hpp"
#include "dao/CharacterDao.hpp"
#include "init_db.hpp"

#include <iostream>
#include <string>

int main() {
    try {
        // Конфигурация: conn-строка и каталог миграций берутся из env
        // (ATHANOR_PG_DSN), путь к tables_config.json инжектится CMake.
        const app::Config cfg = app::configFromEnv();

        pqxx::connection conn(cfg.pgDsn);

        // Этап 1: схема (справочники + игровое состояние) → данные.
        // V1 не идемпотентна (CREATE TABLE без IF NOT EXISTS), поэтому
        // применяем её только на пустой базе; V2 повторяема.
        {
            pqxx::nontransaction tx(conn);
            const bool schema_present =
                tx.exec("SELECT to_regclass('public.world') IS NOT NULL")[0][0]
                    .as<bool>();
            if (!schema_present)
                apply_migration(conn,
                                cfg.migrationsDir + "/V1__initial_schema.sql");
        }
        apply_migration(conn, cfg.migrationsDir + "/V2__game_state.sql");
        load_prepared_data(conn, ATHANOR_CONFIG_PATH);

        // Слой CRUD игрового состояния доступен.
        repository::CharacterDao dao(conn);

        std::cout << "Пайплайн готов: схема + справочники + игровое состояние.\n";
        // Явный сброс: буфер не должен зависеть от штатного завершения
        // процесса (на этой системе libpqxx.so падает в __cxa_finalize,
        // см. AGENTS.md).
        std::cout.flush();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}