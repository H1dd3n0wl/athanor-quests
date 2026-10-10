# Явный список источников: отказ от file(GLOB ...), чтобы добавление/удаление
# .cpp не требовало повторной генерации конфигурации (перегенерация была нужна
# с GLOB: новый файл не попадал в сборку до повторного cmake -S . -B build).
set(REPO_SOURCES
    init_db.cpp
    parser/src/CsvTable.cpp
    parser/src/ParserRegistry.cpp
    parser/src/TableLoader.cpp
    parser/src/handlers/AthanorArtifactParser.cpp
    parser/src/handlers/AthanorCreatureParser.cpp
    parser/src/handlers/AthanorFractionParser.cpp
    parser/src/handlers/AthanorHorseParser.cpp
    parser/src/handlers/AthanorItemParser.cpp
    parser/src/handlers/AthanorPotionParser.cpp
    parser/src/handlers/AthanorSkillParser.cpp
    parser/src/handlers/AthanorSpellParser.cpp
    parser/src/handlers/PseudonorArtifactParser.cpp
    parser/src/handlers/PseudonorFractionParser.cpp
    parser/src/handlers/PseudonorHorseParser.cpp
    parser/src/handlers/PseudonorItemParser.cpp
    parser/src/handlers/PseudonorSkillParser.cpp
    parser/src/handlers/PseudonorSpellParser.cpp
    parser/src/handlers/PseudonorStoneParser.cpp
)

add_library(repo STATIC ${REPO_SOURCES})

target_include_directories(repo PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/parser/include)

# pqxx теперь зависит именно от repo (init_db.hpp использует pqxx::connection),
# а не от исполняемого файла.
target_link_libraries(repo PUBLIC utils ${RAPIDCSV_TARGET} ${NLOHMANN_JSON_TARGET} ${PQXX_TARGET})

# Путь к tables_config.json задаётся на этапе конфигурации и попадает в код
# как абсолютный путь — не зависит от рабочей директории запуска.
target_compile_definitions(repo PRIVATE
    ATHANOR_CONFIG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/parser/tables_config.json")

athanor_target_defaults(repo)