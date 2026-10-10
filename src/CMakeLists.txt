add_executable(bot main.cpp)

# src/ нужен для include путей вида <app/...> из main.cpp.
target_include_directories(bot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# Единый источник абсолютного пути к tables_config.json: используется и in
# repo (загрузка prepared_data), и в bot (main.cpp).
set(AQ_TABLES_CONFIG "${CMAKE_SOURCE_DIR}/src/repository/parser/tables_config.json")

add_subdirectory(repository)
add_subdirectory(model)
add_subdirectory(game)
add_subdirectory(app)

# pqxx напрямую к bot не подключаем — он приходит транзитивно через repo.
target_link_libraries(bot PRIVATE repo model game app)

target_compile_definitions(bot PRIVATE
    ATHANOR_CONFIG_PATH="${AQ_TABLES_CONFIG}")

athanor_target_defaults(bot)