add_executable(bot main.cpp)
add_executable(demo demo_main.cpp)
add_executable(prepare prepare_main.cpp)

# src/ нужен для include путей вида <app/...> из main.cpp.
target_include_directories(bot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(prepare PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# Единый источник абсолютного пути к tables_config.json: используется и in
# repo (загрузка prepared_data), и в демо-сцене (demo_main.cpp).
set(AQ_TABLES_CONFIG "${CMAKE_SOURCE_DIR}/src/repository/parser/tables_config.json")

add_subdirectory(repository)
add_subdirectory(model)
add_subdirectory(game)
add_subdirectory(app)
# Второй аргумент — binary-директория подпроекта: иначе она была бы
# build/src/bot и конфликтовала с исполняемым файлом bot (CWD build/src —
# рабочее соглашение для относительных путей в tables_config.json).
add_subdirectory(bot ${CMAKE_CURRENT_BINARY_DIR}/botlib)

# Симулятор нажатий кнопок (src/sim_main.cpp): временная БД, фейковый
# Telegram, весь сценарий чата — см. database/simulate_bot.sh
add_executable(sim sim_main.cpp)
target_include_directories(sim PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(bot PRIVATE botlib repo model game app)
target_link_libraries(demo PRIVATE repo model game app)
target_link_libraries(sim PRIVATE botlib repo model game app)
# prepare — только файлы (парсеры из repo), БД и игровые сервисы не нужны.
target_link_libraries(prepare PRIVATE repo model)

foreach(tgt bot demo sim prepare)
    target_compile_definitions(${tgt} PRIVATE
        ATHANOR_CONFIG_PATH="${AQ_TABLES_CONFIG}")
    athanor_target_defaults(${tgt})
endforeach()
