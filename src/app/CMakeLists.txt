# app — каркас приложения: конфигурация процесса из переменных окружения (Config).
set(APP_SOURCES
    Config.cpp
)

add_library(app STATIC ${APP_SOURCES})

target_include_directories(app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

athanor_target_defaults(app)