add_executable(bot main.cpp)
target_link_libraries(bot PRIVATE pqxx)
target_include_directories(bot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/include)

add_subdirectory(repository)
target_link_libraries(bot PRIVATE repo)
