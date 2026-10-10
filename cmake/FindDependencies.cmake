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
    set(PQXX_TARGET PkgConfig::pqxx)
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