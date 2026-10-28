# game — чистая игровая логика над model+repository: поиск по справочникам,
# лист персонажа, тренировка, экипировка, артефакты, порталы между мирами.
# Не знает про Telegram и состояние боя.
set(GAME_SOURCES
    ArtifactService.cpp
    CatalogQuery.cpp
    CharacterService.cpp
    ClassRules.cpp
    EquipmentService.cpp
    SkillFamilies.cpp
    TrainingService.cpp
    TravelService.cpp
)

add_library(game STATIC ${GAME_SOURCES})

target_include_directories(game PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(game PUBLIC model repo)

athanor_target_defaults(game)