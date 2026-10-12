# model — домен игры. Сейчас header-only (templates/ + instances/).
# Перевести в STATIC, когда появятся .cpp-реализации (CharacterSheet и т.п.).
add_library(model INTERFACE)

target_include_directories(model INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})