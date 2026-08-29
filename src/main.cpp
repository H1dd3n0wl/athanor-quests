#include <iostream>
#include <pqxx/pqxx>
#include <repository/init_db.hpp>

using namespace std;

int main() {

    try {
        prepare_data();

        // pqxx::connection conn("host=localhost dbname=aq_db "
        //                       "user=postgres password=123");

        // apply_migration(conn,
        //                 "../../database/migrations/V1__initial_schema.sql");

        // pqxx::work txn(conn);
        // txn.exec("CREATE TABLE SpellType (id SERIAL PRIMARY KEY, name "
        //          "VARCHAR(10) NOT NULL)");
        // txn.commit();

    } catch (std::exception const& e) {
        cerr << e.what() << '\n';
    }
}
