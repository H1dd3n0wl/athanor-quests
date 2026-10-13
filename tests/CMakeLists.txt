# Юнит-тесты проекта. Включаются опцией -DBUILD_TESTS=ON; GoogleTest
# тянется через FetchContent (пин версии, системный пакет приоритетнее).

include(FetchContent)
FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2)
# gtest_force_shared_crt — для MSVC; на Linux безвредно.
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# Тесты правил game/: фикстуры — в Catalog и лист персонажа в памяти,
# без PostgreSQL (CharacterDao в тестовом режиме — без соединения).
add_executable(game_rules_test game_rules_test.cpp)
target_link_libraries(game_rules_test PRIVATE game repo model GTest::gtest_main)
athanor_target_defaults(game_rules_test)

include(GoogleTest)
gtest_discover_tests(game_rules_test)
