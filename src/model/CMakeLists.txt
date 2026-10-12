# model — домен игры: справочные шаблоны (templates/) и рантайм-сущности
# (instances/). I/O нет. Стал STATIC после появления логики CharacterSheet.
set(MODEL_SOURCES
    instances/CharacterSheet.cpp
)

add_library(model STATIC ${MODEL_SOURCES})

target_include_directories(model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

athanor_target_defaults(model)
