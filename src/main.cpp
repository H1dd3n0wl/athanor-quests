#include <iostream>
#include <pqxx/pqxx>

using namespace std;

int main() {

    try {
        pqxx::connection conn(
            "host=localhost dbname=aq_db user=postgres password=123");
        pqxx::work txn(conn);
        txn.exec("CREATE TABLE SpellType (id SERIAL PRIMARY KEY, name "
                 "VARCHAR(10) NOT NULL)");
        txn.commit();

    } catch (std::exception const& e) {
        cerr << e.what();
    }
}