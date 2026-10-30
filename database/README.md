# database — схема, данные и валидация

Каталог данных проекта: SQL-миграции схемы, сырые выгрузки правил,
нормализованные CSV для загрузки в PostgreSQL и скрипт валидации на
чистой базе.

```
database/
  migrations/     V1__initial_schema.sql … V7__free_notes.sql
  seed_data/      16 исходных CSV — редактируемый источник истины
  prepared_data/  29 нормализованных CSV — выход парсеров (в репозитории)
  validate.sh     валидация на временной чистой базе
```

## Два слоя данных

1. **`seed_data/`** — сырьё: `;`-разделитель, русские заголовки, UTF-8 (в
   15 из 16 файлов есть BOM, окончания строк смешанные CRLF/LF — парсеры
   этого не чувствуют). Правки вносятся **только сюда**.
2. **`prepared_data/`** — нормализованный выход: `,`-разделитель, английские
   заголовки, id и FK. **Имя файла = имя таблицы БД** (по этому
   соответствию идёт `COPY`). Файлы в репозитории закоммичены и вручную не
   правятся: перегенерация — бинарником `prepare`
   (`(cd build/src && ./prepare)`, парсерный слой
   `src/repository/parser/`, см. [его README](../src/repository/parser/README.md)).

Соответствие «seed → парсер → prepared»: каждым seed-файлом занимается
свой обработчик `src/repository/parser/src/handlers/*` (список — в README
парсера). Порядок парсинга значим: фракции обрабатываются первыми, чтобы
`getOrCreateIdByName` не создавал пустых заглушек вместо полных строк.

Отметки в `src/repository/parser/tables_config.json`:

- `"generated": true` — файл полностью очищается и регенерируется
  парсерами (24 из 29 prepared-таблиц);
- без флага — ручные или вспомогательные файлы: `world.csv` (миры 1/2),
  `equipment_type.csv` (дублирует INSERT из V2), `world_artifact.csv`,
  `gem.csv` (оба — пустые, только заголовки);
- `item_stone.csv` производится парсером, но флаг не помечен — при
  регенерации дубли отсекаются дедупликацией, устаревшие строки не
  удалятся.

Пустые prepared-таблицы (`world_artifact`, `gem`) загружаются как есть:
`COPY` строк не добавляет, валидация их счётчиков (0 = 0) проходит.

## migrations/ — схема PostgreSQL

Миграции исполняет приложение: `repository::apply_migration()` выполняет
файл целиком одной транзакцией. Файлы содержат только DDL; данные
приходят отдельно (`load_prepared_data`). Применяются при старте `demo` и
`bot`.

| Файл | Содержимое | Идемпотентность |
|---|---|---|
| `V1__initial_schema.sql` | 27 справочных/шаблонных таблиц (8 простых справочников, 11 шаблонов мира, 8 связных m:n с составным PK и `ON DELETE CASCADE`) + индексы | **Нет** (CREATE TABLE без IF NOT EXISTS) — применяется только на пустой базе |
| `V2__game_state.sql` | Игровое состояние: `player`, `character`, `item_instance`, связные `character_*`, `character_equipment`; словари `equipment_type`/`equipment_slot` с начальными INSERT | Да (IF NOT EXISTS / DO-блоки / `ON CONFLICT DO NOTHING`) |
| `V3__character_ext.sql` | `money → money_pp`, поля `class_id`, `money_cc`, `legendarium_amount`, `mana`, таблица `character_branch_points` | Да |
| `V4__skill_training.sql` | `skill.category`/`skill.step`, `cost → legendarium_cost`, таблица `training_price` | Да |
| `V5__item_equipment.sql` | `item_template.equipment_type_id → equipment_type` (NULL = предмет не экипировка) | Да |
| `V6__world_portals.sql` | Привязка имущества к миру: `world_id` у `item_instance`, `character_equipment` (PK `(character_id, world_id, equipment_slot_id)`), `character_artifact` (+ частичный уникальный индекс слота в пределах мира), `character_horse`; backfill и индексы | Да |
| `V7__free_notes.sql` | `character_free_item` — произвольные текстовые строки инвентаря игрока (FK `character` CASCADE, FK `world`); привязаны к миру, как вещи | Да |

Особенности:

- `equipment_type` существует и как INSERT в V2, и как
  `prepared_data/equipment_type.csv`; `load_prepared_data()` перед `COPY`
  делает `DELETE` prepared-таблиц, поэтому после первой заливки действует
  CSV. `equipment_slot` в prepared_data отсутствует — слоты живут только
  из V2.
- Справочные таблицы V1 в рантайме read-only; игровое состояние меняется
  только через `repository::CharacterDao` и `game`-сервисы.
- Максимальная мана в БД не хранится — считается в
  `model::CharacterSheet::maxMana()`; уровень персонажа — кэш суммы
  очков веток (`character_branch_points`).
- Имущество привязано к миру (`world_id`): портал меняет только
  `character.world_id`, а вещи, экипировка, артефакты и лошади остаются
  в прежнем мире. Навыки, заклинания, мана и очки веток миром не
  ограничены; деньги раздельные (`money_pp`/`money_cc`/`legendarium_amount`).

## validate.sh — проверка на чистой базе

```bash
./database/validate.sh
```

Требования: собранный `build/src/demo`, `psql` в PATH, PostgreSQL 13+
(`DROP DATABASE ... WITH (FORCE)`), права на создание/удаление баз.
Единственная настраиваемая переменная — `ATHANOR_PG_DSN` (дефолт совпадает
с `app::Config`); остальные переменные окружения (`ATHANOR_MIGRATIONS_DIR`
и др.) наследуются и передаются в `demo` молча.

Что делает (bash, `set -euo pipefail`):

1. Разбирает DSN на служебный (подмена `dbname` на `postgres`) и
   валидационный (`aq_validate_<pid>` — уникально для параллельных
   запусков); поддержаны keyword- и URI-формат.
2. `trap cleanup EXIT` — временная база удаляется **всегда**, включая
   падение.
3. Создаёт базу, запускает `demo` **из CWD `build/src`** (обязательно для
   относительных путей `tables_config.json`): миграции V1–V7 →
   `DELETE`+`COPY` prepared-данных → `loadCatalog` → демо-сцены на
   временных персонажах.
4. Пост-проверки:
   - счётчики: для каждого `prepared_data/*.csv` — строк без заголовка
     против `SELECT count(*)`;
   - непустота ключевых справочников (`world`, `fraction`,
     `character_class`, `skill`, `spell`, `item_template`, `artifact`,
     `horse`, `training_price`, `equipment_type`, `rarity`);
   - целостность **всех** внешних ключей — динамический обход
     `pg_constraint` (для каждой FK строится «ребёнок без родителя» с
     учётом MATCH SIMPLE);
   - синхронность identity-последовательностей (`last_value >= max(id)`);
   - чистота игрового состояния после demo (все `character*`/`item_instance`
     пусты; строка игрока «Демо» — штатный оговорённый остаток).
5. Код возврата 0 — валидация пройдена.

## Связь с кодом

- `apply_migration` / `load_prepared_data` — `src/repository/init_db.*`;
- загрузка prepared-CSV в память — `repository::loadCatalog()`
  (`src/repository/dao/Catalog.*`);
- генерация prepared-файлов — `src/repository/parser/` (офлайн);
- конфигурация таблиц (пути, разделители, колонки, флаги `generated`) —
  `src/repository/parser/tables_config.json`.
