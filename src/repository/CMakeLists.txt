file(GLOB_RECURSE sources ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

add_library(repo STATIC ${sources})

target_include_directories(repo PUBLIC "parser/include/")
        
target_link_libraries(repo PUBLIC utils rapidcsv nlohmann_json::nlohmann_json)


