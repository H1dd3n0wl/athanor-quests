# bot — Telegram-слой поверх game (tgbot-cpp). Точка входа — src/main.cpp.
set(BOT_SOURCES
    BotApp.cpp
    CommandBus.cpp
    text_router.cpp
    artifacts.cpp
    assets.cpp
    character.cpp
    help_text.cpp
    inventory.cpp
    portals.cpp
    training.cpp
    wiki.cpp
    views/catalog_views.cpp
    views/sheet_view.cpp
)

add_library(botlib STATIC ${BOT_SOURCES})

# Имя цели botlib, а не bot: таргет bot — уже исполняемый файл (main.cpp).
target_include_directories(botlib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(botlib PUBLIC game app TgBot::TgBot)

athanor_target_defaults(botlib)
