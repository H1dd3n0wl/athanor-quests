#include <iostream>
#include <repository/init_db.hpp>

int main() {
    try {
        prepare_data();
    } catch (std::exception const& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
