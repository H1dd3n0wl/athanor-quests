# src/app — конфигурация процесса

Минимальный каркас уровня процесса: всё, что относится к запуску
приложения, а не к игре или Telegram. Фактически в каталоге один объект —
`app::Config` с фабрикой `configFromEnv()`.

Каталог не зависит ни от `model`, `repository`, `game`, `bot` — только от
`<string>`/`<cstdlib>` и от макроса `ATHANOR_PROJECT_ROOT` (абсолютный
корень репозитория, инжектится CMake-функцией `athanor_target_defaults`
из `cmake/Options.cmake`).

## Состав

| Файл | Назначение |
|---|---|
| `Config.hpp` | `struct app::Config { pgDsn, migrationsDir, botToken }` и объявление `configFromEnv()` |
| `Config.cpp` | Чтение переменных окружения; helper `env_or` |
| `CMakeLists.txt` | Статическая библиотека `app` (один `.cpp`, без линковки) |

## Переменные окружения

| Поле `Config` | Переменная | Дефолт |
|---|---|---|
| `pgDsn` | `ATHANOR_PG_DSN` | `host=localhost dbname=aq_db user=postgres` (без пароля — см. `PGPASSWORD`/`~/.pgpass`) |
| `migrationsDir` | `ATHANOR_MIGRATIONS_DIR` | `<корень проекта>/database/migrations` |
| `botToken` | `ATHANOR_BOT_TOKEN` | пусто (для `bot` обязателен) |

Поведение `env_or`: отсутствующая переменная **и пустая строка** считаются
незаданным значением — возвращается дефолт. Дефолтный DSN совпадает с тем,
который используется в `database/validate.sh`.

Дефолтный DSN и миграции позволяют запустить `demo` без единой переменной
окружения; бот без `ATHANOR_BOT_TOKEN` не стартует (проверка — в
`src/main.cpp`, не в `Config`).

## Кто читает

- `src/main.cpp` — `configFromEnv()` → проверка токена → `bot::BotApp(cfg)`;
- `src/demo_main.cpp` — `configFromEnv()` → соединение и миграции;
- `src/bot/BotApp.cpp` — конструктор принимает `const app::Config&`.

Путь к `tables_config.json` **не** входит в `Config`: он передаётся отдельным
макросом `ATHANOR_CONFIG_PATH` (compile-definition из CMake) и используется
только в `demo`.

## Сборка

`add_library(app STATIC Config.cpp)`, публичный include-путь — корень
каталога (`#include "Config.hpp"`). `ATHANOR_PROJECT_ROOT` приходит как
PRIVATE compile-definition через `athanor_target_defaults(app)`.
