add_executable(bot main.cpp)

# src/ нужен для include путей вида <repository/...> и <model/...>.
target_include_directories(bot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# pqxx к bot напрямую не подключаем — он приходит транзитивно через repo.
target_link_libraries(bot PRIVATE repo model)

add_subdirectory(repository)
add_subdirectory(model)

athanor_target_defaults(bot)