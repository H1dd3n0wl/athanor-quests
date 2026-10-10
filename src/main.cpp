#include <iostream>
#include <repository/init_db.hpp>

int main() {
    try {
        // prepare_data();

        // pqxx::connection conn("host=localhost dbname=aq_db "
        //                       "user=postgres password=123");

        // // 1. Схема: выполняем DDL-миграцию.
        // apply_migration(conn,
        //                 "../../database/migrations/V1__initial_schema.sql");

        // // 2. Данные: загружаем prepared_data/*.csv через COPY FROM STDIN.
        // load_prepared_data(conn,
        //                    "../../src/repository/parser/tables_config.json");

    } catch (std::exception const& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
