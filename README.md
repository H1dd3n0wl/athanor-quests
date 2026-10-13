# AthanorQuests

Конвейер «CSV → PostgreSQL» + Telegram-бот-справочник для настольного RPG
«Атанорские Миссии» (по одноимённой энциклопедии).

Проект делает две вещи:

1. **Пайплайн данных** — сырые CSV-выгрузки правил (`database/seed_data`,
   русские заголовки, `;`) парсерами приводятся к нормализованным
   `database/prepared_data/*.csv` (английские заголовки, id) и загружаются
   в PostgreSQL через `COPY`.
2. **Бот** (`./bot`) — справочный инструмент и личный трекер персонажа:
   поиск по энциклопедии, создание персонажей, обучение и экипировка строго
   по правилам, кошелёк, инвентарь, артефакты. Игровой процесс (бой, кубы,
   путешествия) ведёт гейммастер за столом — бот его не эмулирует.

## Зависимости

Системные:

- CMake ≥ 3.26, компилятор с поддержкой C++20;
- PostgreSQL (сервер + `psql`);
- `libpqxx` (Debian/Ubuntu: `libpqxx-dev`; ищется через `find_package(pqxx)`
  или `pkg-config`; сборка предпочитает статическую `libpqxx.a` — см.
  `AGENTS.md`, раздел об известной проблеме);
- для бота: `libboost-dev` (заголовки) и `libcurl4-openssl-dev` —
  требования tgbot-cpp.

Тянутся автоматически при конфигурации (FetchContent, нужна сеть):

- `rapidcsv` v9.07, `nlohmann/json` v3.12.0, `tgbot-cpp` v1.13.

## Сборка

```bash
cmake -S . -B build
cmake --build build -j
```

Юнит-тесты правил `src/game/` включаются отдельной опцией (тянут GoogleTest
через FetchContent) и не требуют PostgreSQL:

```bash
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build -j
ctest --test-dir build
```

Подробнее — [tests/README.md](tests/README.md).

## Запуск

Рабочий каталог **обязателен**: `build/src` — оттуда резолвятся относительные
пути внутри `tables_config.json`. Сам путь к конфигу инжектится на этапе
сборки и от CWD не зависит.

```bash
# Демо-сцена (этапы 1–4, без Telegram): миграции → COPY → сцены
(cd build/src && ./demo)

# Бот (долгое ожидание, остановка — Ctrl+C)
(cd build/src && ./bot)

# Перегенерация prepared_data из seed_data (офлайн, без БД)
(cd build/src && ./prepare)
```

Переменные окружения (см. `src/app/Config.*`):

| Переменная | Назначение | Дефолт |
|---|---|---|
| `ATHANOR_PG_DSN` | conn-строка libpqxx (без пароля в дефолте: используйте `PGPASSWORD`, `~/.pgpass` или полный DSN в этой переменной) | `host=localhost dbname=aq_db user=postgres` |
| `ATHANOR_MIGRATIONS_DIR` | каталог миграций `V*.sql` | `<корень проекта>/database/migrations` |
| `ATHANOR_BOT_TOKEN` | токен Telegram; **без него `bot` не стартует** | — |

Миграции `V1`–`V5` применяются при старте обоих бинарей (V1 — только на пустой
базе, она неидемпотентна; V2–V5 повторяемы). `demo` дополнительно заново
грузит prepared-данные (идемпотентно: `DELETE` → `COPY`), `bot` работает с
готовой базой и данные не перезагружает — сначала запустите `demo`.

## Валидация на чистой базе

```bash
./database/validate.sh
```

Создаёт временную базу, прогоняет на ней `demo` (миграции + COPY + сцены) и
проверяет: счётчики prepared-таблиц БД↔CSV, непустоту ключевых справочников,
целостность всех внешних ключей, синхронность identity-последовательностей и
чистоту игрового состояния после demo. Временная база удаляется всегда.
Код возврата 0 — всё в порядке.

## Структура

```
database/
  seed_data/       исходные CSV (правила, русские заголовки) — редактируемый
                   источник истины
  prepared_data/   нормализованные CSV — ГЕНЕРИРУЮТСЯ парсерами, вручную
                   не правятся
  migrations/      V1–V5 (SQL, комментарии на русском)
  validate.sh      валидация на чистой базе
src/
  model/           доменные типы (templates/ — справочные, instances/ —
                   игровое состояние); без I/O
  repository/      загрузка БД (init_db), DAO, парсеры CSV (parser/)
  game/            игровая логика и правила (TrainingService,
                   EquipmentService, ArtifactService, ClassRules, …)
  app/             конфигурация процесса (env)
  bot/             Telegram-слой (botlib): BotApp, шина команд, views
  main.cpp         точка входа бота
  demo_main.cpp    демо-сцена этапов 1–4
  prepare_main.cpp точка входа парсеров (регенерация prepared_data)
include/utils/     общие утилиты (строки, логгер)
```

## Документация

Каждый структурный элемент имеет собственный README с описанием назначения,
технологий, связей с остальным кодом и точек использования:

| Документ | Содержание |
|---|---|
| [src/README.md](src/README.md) | Слои кода, диаграмма зависимостей, точки входа, конвенции |
| [src/model/README.md](src/model/README.md) | Доменные типы: `templates/` и `instances/`, агрегат `CharacterSheet` |
| [src/repository/README.md](src/repository/README.md) | Миграции и `COPY`, кэш `Catalog`, CRUD `CharacterDao` |
| [src/repository/parser/README.md](src/repository/parser/README.md) | Офлайн-конвейер seed → prepared: архитектура, конфиг, обработчики |
| [src/game/README.md](src/game/README.md) | Игровая логика: сервисы, правила, enum-результаты |
| [src/app/README.md](src/app/README.md) | Конфигурация процесса (переменные окружения) |
| [src/bot/README.md](src/bot/README.md) | Telegram-слой: CommandBus, сессии, команды, views |
| [include/utils/README.md](include/utils/README.md) | Общие утилиты: разбор строк, логгер |
| [database/README.md](database/README.md) | Схема V1–V5, seed/prepared-данные, `validate.sh` |
| [tests/README.md](tests/README.md) | Юнит-тесты правил `game/` (GoogleTest, без БД) |
| [cmake/README.md](cmake/README.md) | Модули сборки, зависимости, таргеты |
| [diagrams/README.md](diagrams/README.md) | Рабочие документы проектирования (каталог вне git) |

Подробная карта кода и правила пайплайна — также в `AGENTS.md`
(файл локальный, в git не входит).

## Правила данных

- Правки — только в `seed_data`; `prepared_data` перегенерируются парсерами
  (`src/repository/parser/`, конфиг — `tables_config.json`) и никогда не
  правятся руками.
- Справочные таблицы (V1) в рантайме read-only; игровое состояние меняется
  только через `game`-сервисы и `CharacterDao`.
- Тексты кода, комментарии и доки — на русском.
