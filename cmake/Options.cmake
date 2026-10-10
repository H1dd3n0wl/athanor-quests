# Дополнительные настройки сборки для таргетов проекта.
# Включается из корневого CMakeLists.txt до создания таргетов.

option(ENABLE_WARNINGS "Включить дополнительные предупреждения компилятора" ON)
option(ENABLE_SANITIZERS "Включить AddressSanitizer + UBSan (только для Debug)" OFF)

# Единые для всех таргетов флаги компиляции и определения.
# Вызывать athanor_target_defaults(<target>) после add_library/add_executable.
function(athanor_target_defaults target)
    # Предупреждения для GCC/Clang (политику для MSVC не задаём).
    if(ENABLE_WARNINGS AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
        )
    endif()

    # Санитайзеры — только в Debug, чтобы не тормозить Release.
    if(ENABLE_SANITIZERS AND CMAKE_BUILD_TYPE STREQUAL "Debug")
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()

    # Абсолютный путь к корню репозитория: избавляет код от хрупких
    # относительных путей «относительно build/src».
    target_compile_definitions(${target} PRIVATE
        ATHANOR_PROJECT_ROOT="${CMAKE_SOURCE_DIR}"
    )
endfunction()