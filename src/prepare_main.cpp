// prepare — точка входа офлайн-конвейера парсеров: читает raw-данные из
// database/seed_data и пересчитывает database/prepared_data (нормализованные
// CSV с id; таблицы с "generated": true в tables_config.json очищаются и
// перезаписываются целиком). PostgreSQL не нужен — конвейер работает только
// с файлами.
//
// Рабочий каталог обязателен: build/src — оттуда резолвятся относительные
// пути seed/prepared_data внутри tables_config.json (путь к самому конфигу
// абсолютный, инжектится на этапе сборки).

#include "ParserRegistry.hpp"
#include "init_db.hpp"
#include "utils/logger.hpp"

#include <exception>
#include <iostream>
#include <string>

int main() {
    try {
        // Запуск из build/src обязателен: пути seed/prepared_data в
        // tables_config.json относительные (см. init_db.hpp).
        requireDataLayout();
        utils::log_info(
            "Конвейер подготовки данных: seed_data -> prepared_data");
        ParserRegistry registry;
        registry.parse_all();
        utils::log_info("Готово: prepared_data перегенерированы.");
    } catch (const std::exception& e) {
        utils::log_error(std::string("Конвейер парсеров упал: ") + e.what());
        std::cout.flush();
        std::cerr.flush();
        return 1;
    }
    std::cout.flush();
    std::cerr.flush();
    return 0;
}
