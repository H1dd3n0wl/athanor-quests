file(GLOB_RECURSE sources ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

add_library(repo STATIC ${sources})

target_include_directories(repo PUBLIC "parser/include/")
target_include_directories(repo PUBLIC ${CMAKE_SOURCE_DIR}/include)

target_compile_definitions(repo PUBLIC ATANOR_ENTRIES_PATH="${CMAKE_SOURCE_DIR}/database/seed_data/atanor_entries/")
target_compile_definitions(repo PUBLIC PSEUDONOR_ENTRIES_PATH="${CMAKE_SOURCE_DIR}/database/seed_data/pseudonor_entries/")

target_link_libraries(repo PUBLIC rapidcsv nlohmann_json::nlohmann_json)


