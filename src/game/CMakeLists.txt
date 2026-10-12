# game — чистая логика (поиск по справочникам, позже валидации листа
# персонажа). Не знает про Telegram и состояние боя.
set(GAME_SOURCES
    CatalogQuery.cpp
)

add_library(game STATIC ${GAME_SOURCES})

target_include_directories(game PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(game PUBLIC model repo)

athanor_target_defaults(game)