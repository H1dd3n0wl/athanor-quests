cmake_minimum_required(VERSION 3.26)
project(AthanorQuests VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_TESTS "Build unit tests" OFF)

include(cmake/Options.cmake)
include(cmake/FindDependencies.cmake)

add_library(utils STATIC include/utils/string_utils.hpp
                         include/utils/string_utils.cpp
                         include/utils/logger.hpp
                         include/utils/logger.cpp)

target_include_directories(utils PUBLIC include)

athanor_target_defaults(utils)

add_subdirectory(src)

# Юнит-тесты включаются опцией: cmake -DBUILD_TESTS=ON (тянут GoogleTest
# через FetchContent). Запуск: ctest --test-dir build.
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()