# src/repository — доступ к данным

Статическая библиотека `repo`: единственный слой проекта, который знает о
PostgreSQL и CSV. Задачи три:

1. **Инициализация и наполнение БД** (`init_db.*`) — применение
   SQL-миграций `V*.sql` и загрузка `database/prepared_data/*.csv` через
   `COPY ... FROM STDIN`.
2. **Кэш справочников в RAM** (`dao/Catalog.*`) — одной транзакцией читаются
   все справочные и шаблонные таблицы (включая связи m:n) в структуру
   `repository::Catalog`; это read-only источник для всего рантайма.
3. **CRUD игрового состояния** (`dao/CharacterDao.*`) — чтение и запись
   таблиц игроков, персонажей, экземпляров предметов и связных таблиц
   (навыки, заклинания, артефакты, лошади, экипировка, очки прокачки).

Внутри каталога лежит также `parser/` — офлайн-фреймворк парсеров,
образующих `prepared_data` из сырых `seed_data` (см. отдельный README:
[parser/README.md](parser/README.md)). В рантайме `bot`/`demo` парсеры не
участвуют.

## Технологии

- **libpqxx**: `pqxx::work` (запись с явным `commit()`), `pqxx::nontransaction`
  (чтение), параметризованные запросы `tx.exec(sql, pqxx::params{...})`
  (обёртка вместо `exec_params`, который в libpqxx 7.10 помечен deprecated);
- **`COPY`** через `pqxx::stream_to::raw_table` — потоковая загрузка CSV
  (пустая ячейка → SQL `NULL`);
- **топологическая сортировка FK (алгоритм Кана)** — порядок загрузки
  таблиц строится из `information_schema`; цикл FK → исключение;
- **сброс identity-последовательностей** — `setval(pg_get_serial_sequence(...), max(id))`
  после каждой загрузки;
- **nlohmann/json** — разбор `tables_config.json`;
- **rapidcsv** — чтение prepared-CSV.

## Структура

```
src/repository/
  init_db.hpp/.cpp        соединение, миграции, COPY prepared-данных
  dao/Catalog.hpp/.cpp    RAM-кэш справочников + поиск byId
  dao/CharacterDao.hpp/.cpp CRUD игрового состояния
  parser/                 офлайн-парсеры seed → prepared (см. свой README)
  CMakeLists.txt          цель repo (явный список исходников)
```

## init_db: соединение, миграции, загрузка

```cpp
pqxx::connection connect_or_throw(const std::string& dsn);
void apply_migration(pqxx::connection&, const std::string& filepath);
void load_prepared_data(pqxx::connection&, const std::string& config_path);
```

- `connect_or_throw` превращает ошибку `pqxx` в понятное сообщение с
  подсказкой про переменную `ATHANOR_PG_DSN`.
- `apply_migration` выполняет SQL-файл целиком одним `exec()` в одной
  транзакции. По конвенции файлы миграций содержат только DDL.
- `load_prepared_data` — идемпотентная заливка:
  1. читает `config_path` (абсолютный макрос `ATHANOR_CONFIG_PATH`) и
     отбирает таблицы, у которых подстрока `prepared_data` встречается в
     `path` (seed-каталог отсекается этим фильтром);
  2. `DELETE` в **обратном** топологическом порядке;
  3. `COPY` в топологическом порядке FK (родительские таблицы раньше
     дочерних), порядок детерминирован (лексикографически первый готовый
     кандидат), цикл FK → исключение;
  4. сброс последовательностей identity для загруженных таблиц.

Пути к CSV **относительные** (`../../database/prepared_data/...`) и
разрешаются от текущего каталога процесса — отсюда соглашение запускать
`demo`/`bot` из `build/src`.

## dao/Catalog: справочники в RAM

`struct Catalog` — 21 вектор сущностей модели (`worlds`, `rarities`,
`elements`, `classes`, `skills`, `spells`, `items`, `artifacts`, …) плюс
20 id-индексов (`unordered_map<int, size_t>`) для поиска за O(1) через
шаблоны `repository::byId(vec, idx, id)` (перегрузки const/mutable).

`Catalog loadCatalog(pqxx::connection&)` одной транзакцией читает 21
справочную таблицу и 9 таблиц m:n, развёрнутых в поля объектов
(`creature_habitation`, `horse_element`, `world_artifact`, `item_element`,
`item_fraction`, `item_stone`, `spell_element`, `skill_requirement`,
`custom_skill_requirement`), затем вызывает `Catalog::buildIndexes()`.

Каталог читается всем слоем `game` и `bot` как `const repository::Catalog&`;
в рантайме не меняется. Вызывается на старте: `BotApp.cpp`, `demo_main.cpp`.

## dao/CharacterDao: CRUD игрового состояния

Таблицы: `player`, `character`, `character_branch_points`, `item_instance`,
`character_skill`, `character_spell`, `character_artifact` (включая
`slot_id` для надетых артефактов), `character_horse`, `character_equipment`.

Методы сгруппированы по секциям (по одной SQL-операции на вызов). Одиночные
записи сами открывают свою транзакцию; пакетные записи идут одной
транзакцией: сервис открывает `pqxx::work tx(dao.connection())` и передаёт
tx в перегрузки `createCharacter`/`updateCharacter`/`addBranchPoints`/
`learnSkill` — мультистрочные операции атомарны («всё или ничего»):

- **Игрок**: `findOrCreatePlayer(telegramId, displayName)`, `findPlayer`,
  `setActiveCharacter`;
- **Персонаж**: `createCharacter`, `getCharacter`, `charactersOf`,
  `setCharacterLocation`, `updateCharacter` (уровень/опыт/деньги/Легендариум/мана),
  `removeCharacter`;
- **Лист персонажа**: `loadSheetParts(characterId)` — все составляющие листа
  одним заходом (4 запроса: предметы всех миров; надетые предметы и
  артефакты с миром; все артефакты, лошади и очки веток; навыки и
  заклинания) — структура `SheetParts` (`OwnedRow`/`SlotRow` несут
  `worldId`); раскладка «текущий мир / другой мир» — в
  `CharacterService::fillSheet`;
- **Очки прокачки**: `addBranchPoints` (upsert `spent += delta`);
- **Предметы**: `addItemInstance`, `removeItemInstance`;
- **Навыки/заклинания**: `hasSkill`/`learnSkill`/`forgetSkill`, аналогично
  для заклинаний;
- **Артефакты**: `addArtifact`, `removeArtifact`, `equipArtifact`,
  `unequipArtifact`;
- **Лошади**: `addHorse`, `removeHorse`;
- **Экипировка**: `equip` (upsert — заменяет прежний предмет в слоте),
  `unequip`.

В тестовом режиме (конструктор без аргументов, см. юнит-тесты `game/`)
соединение не открыто: `connection()` и любой CRUD-вызов бросают
`std::logic_error`.

DAO **не накладывает бизнес-ограничений**: корректность операций
обеспечивают `game`-сервисы поверх него. NULL ↔ `std::optional`
маппится явно.

## Зависимости и связь с остальным кодом

Внешние: `<pqxx/pqxx>`, `rapidcsv.h`, `nlohmann/json.hpp`. Собственные:
`templates/*.hpp`, `instances/*.hpp` (модель), `utils/string_utils.hpp`
(только парсеры).

Линковка (`src/repository/CMakeLists.txt`):
`repo PUBLIC → utils, rapidcsv, nlohmann/json, PQXX_TARGET, model`.
`pqxx` **не** подключается к `bot`/`demo` напрямую — он приходит
транзитивно через `repo`.

Потребители:

| API | Кто вызывает |
|---|---|
| `connect_or_throw`, `apply_migration` | `src/demo_main.cpp`, `src/bot/BotApp.cpp` |
| `load_prepared_data` | только `src/demo_main.cpp` (идемпотентная перезаливка); `bot` работает с готовой базой |
| `loadCatalog` | `BotApp.cpp`, `demo_main.cpp`; дальше `Catalog` передаётся во все `game`-сервисы и бот-модули |
| `byId` | повсеместно в `game/`, `bot/`, `demo_main.cpp` |
| `CharacterDao` | экземпляр в `BotApp` и `demo`; передаётся во все `game`-сервисы |
| `parser/` (`ParserRegistry`) | в рантайме не вызывается никем — см. [parser/README.md](parser/README.md) |

## Как это выполняется в рантайме

Порядок в `demo`: `configFromEnv()` → `connect_or_throw` → `apply_migration`
(V1 на пустой базе, затем V2–V6) → `load_prepared_data` → `loadCatalog` →
`CharacterDao` → демо-сцены. В `bot`: те же шаги, кроме `load_prepared_data`.

`database/validate.sh` гоняет `demo` на временной чистой базе и сверяет
счётчики prepared-таблиц БД↔CSV, целостность всех FK, синхронность
identity-последовательностей и чистоту игрового состояния.

## Сборка

`src/repository/CMakeLists.txt`: `add_library(repo STATIC ...)` с явным
списком `REPO_SOURCES` (включая 16 парсеров `parser/src/handlers/*.cpp`);
публичные include-пути — корень каталога (для `<init_db.hpp>`,
`<dao/...>`) и `parser/include` (для `<CsvTable.hpp>`, `<handlers/...>`);
`ATHANOR_CONFIG_PATH` инжектится как PRIVATE compile-definition.
