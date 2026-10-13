# cmake — модули сборки

Скрипты CMake, подключаемые корневым `CMakeLists.txt` (`include(cmake/…)`).
Явных целей здесь не объявляется — только настройки и функции, которые
распространяются на все таргеты.

## FindDependencies.cmake — зависимости

Единое место поиска и получения сторонних библиотек. Результат
пробрасывается переменными `PQXX_TARGET`, `RAPIDCSV_TARGET`,
`NLOHMANN_JSON_TARGET`, которые используют `src/*/CMakeLists.txt`.

### libpqxx (системная)

Цепочка приоритетов:

1. `find_package(pqxx QUIET)` — конфиг от самосборки (таргет `pqxx::pqxx`);
2. иначе `pkg_check_modules(pqxx REQUIRED IMPORTED_TARGET libpqxx)`;
3. **в ветке pkg-config дополнительно ищется статическая `libpqxx.a`**
   (`CMAKE_FIND_LIBRARY_SUFFIXES=.a` → импортированный таргет
   `aq_pqxx_static`): shared-версия на Debian/GCC 15/glibc даёт
   `double free or corruption` в `__cxa_finalize` при выходе процесса
   (см. `AGENTS.md`); статическая линковка эту проблему обходит;
4. если статической нет — `PkgConfig::pqxx` + предупреждение `message(WARNING …)`.

### FetchContent (сеть нужна при первой конфигурации)

Все три объявлены с `OVERRIDE_FIND_PACKAGE`, поэтому **системный пакет
приоритетнее** скачанного:

| Пакет | Версия (пин) | Таргет |
|---|---|---|
| `rapidcsv` | v9.07 | `rapidcsv::rapidcsv` либо `rapidcsv` |
| `nlohmann_json` | v3.12.0 | имя FetchContent = имя пакета, чтобы перехватить `find_package(nlohmann_json)` внутри tgbot-cpp |
| `tgbot-cpp` | v1.13 | `TgBot::TgBot` (Boost/CURL — системные) |

Вокруг `FetchContent_MakeAvailable(tgbot-cpp)` выставлены
`CMAKE_SKIP_INSTALL_RULES ON` (install(EXPORT) подпроекта конфликтует с
нашей целью nlohmann_json) и `CMAKE_POLICY_DEFAULT_CMP0167 NEW` (Boost
через config-пакет вместо устаревшего модуля).

## Options.cmake — настройки и единые флаги

| Опция | Дефолт | Эффект |
|---|---|---|
| `ENABLE_WARNINGS` | ON | `-Wall -Wextra -Wpedantic -Wshadow` для GCC/Clang |
| `ENABLE_SANITIZERS` | OFF | `-fsanitize=address,undefined` (только Debug) |

Функция `athanor_target_defaults(<target>)` применяет флаги и добавляет
`target_compile_definitions(PRIVATE ATHANOR_PROJECT_ROOT="${CMAKE_SOURCE_DIR}")` —
абсолютный корень репозитория, который использует `app::Config` для
дефолтного каталога миграций.

## Корневой CMakeLists.txt

- `cmake_minimum_required(3.26)`, `project(AthanorQuests VERSION 1.0.0)`,
  C++20 без расширений;
- объявляет статическую библиотеку **`utils`** из `include/utils/*` —
  единственный каталог, описанный вне `src/`;
- `add_subdirectory(src)`;
- опция `BUILD_TESTS` — заглушка: блок `if(BUILD_TESTS)` пуст
  (`add_subdirectory(tests)` закомментирован, каталога `tests/` нет).

## Таргеты проекта

| Цель | Тип | Источники | Где объявлен |
|---|---|---|---|
| `utils` | STATIC | `include/utils/*` | корневой `CMakeLists.txt` |
| `repo` | STATIC | `init_db`, `dao/*`, `parser/*` (вкл. 16 handlers) | `src/repository/CMakeLists.txt` |
| `model` | STATIC | `instances/CharacterSheet.cpp` | `src/model/CMakeLists.txt` |
| `game` | STATIC | 6 сервисов/модулей логики | `src/game/CMakeLists.txt` |
| `app` | STATIC | `Config.cpp` | `src/app/CMakeLists.txt` |
| `botlib` | STATIC | Telegram-слой | `src/bot/CMakeLists.txt` |
| `bot` | exe | `src/main.cpp` | `src/CMakeLists.txt` |
| `demo` | exe | `src/demo_main.cpp` | `src/CMakeLists.txt` |
| `prepare` | exe | `src/prepare_main.cpp` (регенерация prepared_data) | `src/CMakeLists.txt` |
| `game_rules_test` | exe | тесты правил `game/` (при `-DBUILD_TESTS=ON`, GoogleTest) | `tests/CMakeLists.txt` |

Инжектируемые compile-definitions (`src/CMakeLists.txt`):

- `ATHANOR_CONFIG_PATH="${CMAKE_SOURCE_DIR}/src/repository/parser/tables_config.json"` —
  абсолютный путь к конфигу таблиц (для `bot`, `demo`, `prepare` и PRIVATE в `repo`);
- `ATHANOR_PROJECT_ROOT` — через `athanor_target_defaults` для всех целей.

Особенность: `add_subdirectory(bot ${CMAKE_CURRENT_BINARY_DIR}/botlib)` —
binary-директория задана явно, чтобы не конфликтовать с исполняемым
файлом `bot` (рабочий каталог запуска — `build/src`).
