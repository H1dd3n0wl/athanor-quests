# Зависимости: libpqxx (системная), rapidcsv и nlohmann/json (FetchContent).

# libpqxx: самосборка libpqxx ставит CMake-конфиг с таргетом pqxx::pqxx,
# а Debian/Ubuntu-пакеты — только pkg-config. Сначала пробуем find_package,
# при неудаче переключаемся на pkg-config.
find_package(pqxx QUIET)
if(pqxx_FOUND)
    set(PQXX_TARGET pqxx::pqxx)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(pqxx REQUIRED IMPORTED_TARGET libpqxx)

    # На Debian/Ubuntu pkg-config указывает на shared libpqxx-*.so, и процесс
    # падает с "double free" на выходе (STB_GNU_UNIQUE у pqxx::type_name<T>
    # в связке с glibc 2.43/GCC 15, см. AGENTS.md). Поэтому предпочитаем
    # статическую libpqxx.a — ей для линковки нужен только libpq.
    set(_aq_saved_suffixes ${CMAKE_FIND_LIBRARY_SUFFIXES})
    set(CMAKE_FIND_LIBRARY_SUFFIXES .a)
    find_library(AQ_PQXX_STATIC NAMES pqxx)
    set(CMAKE_FIND_LIBRARY_SUFFIXES ${_aq_saved_suffixes})

    if(AQ_PQXX_STATIC)
        find_library(AQ_PQ_LIBRARY NAMES pq REQUIRED)
        add_library(aq_pqxx_static STATIC IMPORTED GLOBAL)
        set_target_properties(aq_pqxx_static PROPERTIES
            IMPORTED_LOCATION "${AQ_PQXX_STATIC}")
        target_include_directories(aq_pqxx_static INTERFACE ${pqxx_INCLUDE_DIRS})
        target_link_libraries(aq_pqxx_static INTERFACE "${AQ_PQ_LIBRARY}")
        set(PQXX_TARGET aq_pqxx_static)
    else()
        message(WARNING
            "Статическая libpqxx.a не найдена — линкуемся с shared-версией; "
            "возможен 'double free' при завершении процесса (см. AGENTS.md).")
        set(PQXX_TARGET PkgConfig::pqxx)
    endif()
endif()

include(FetchContent)

# rapidcsv: тег фиксирует версию (раньше был master — невоспроизводимо).
# OVERRIDE_FIND_PACKAGE отдаёт предпочтение системному пакету, если он есть.
FetchContent_Declare(
  rapidcsv
  GIT_REPOSITORY https://github.com/d99kris/rapidcsv.git
  GIT_TAG v9.07
  OVERRIDE_FIND_PACKAGE
)

FetchContent_MakeAvailable(rapidcsv)
if(TARGET rapidcsv::rapidcsv)
  set(RAPIDCSV_TARGET rapidcsv::rapidcsv)
else()
  set(RAPIDCSV_TARGET rapidcsv)
endif()

FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
    OVERRIDE_FIND_PACKAGE
)

FetchContent_MakeAvailable(json)
if(TARGET nlohmann_json::nlohmann_json)
    set(NLOHMANN_JSON_TARGET nlohmann_json::nlohmann_json)
else()
    set(NLOHMANN_JSON_TARGET nlohmann_json)
endif()