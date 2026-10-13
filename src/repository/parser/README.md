# src/repository/parser — офлайн-конвейер CSV

Фреймворк парсеров, который приводит сырые выгрузки правил
(`database/seed_data/`: `;`-разделитель, русские заголовки, без id) к
нормализованным файлам `database/prepared_data/*.csv` (`,`-разделитель,
английские заголовки, id и FK). Это **офлайн-инструмент**: в рантайме
`bot`/`demo` парсеры не участвуют — они потребляют готовые prepared-файлы
через `load_prepared_data()`. Точка входа — исполняемый таргет `prepare`
(`src/prepare_main.cpp`): запускается из `build/src`, перечитывает
seed-данные и заново пишет prepared-файлы; PostgreSQL не нужен.
Подготовленные файлы хранятся в репозитории как артефакт прогона.

## Архитектура

Паттерн **реестр + стратегия**, поверх единого конфига таблиц.

| Класс | Роль |
|---|---|
| `CsvTable` (`include/CsvTable.hpp`, `src/CsvTable.cpp`) | CSV-таблица в памяти поверх `rapidcsv::Document`: индекс «колонка → значение → строка», дедупликация добавляемых строк по составному ключу id-колонок (`hasRow`/`appendRow`), авто-id (`last_used_id_ = max(id)`), `getOrCreateIdByName`, ленивая запись на диск (`dirty_`, `save()`), `clear()` — полная перезапись файла пустой таблицей |
| `CsvParser` (`include/CsvParser.hpp`) | Абстрактный базовый класс: держит `mainTable` (seed-таблицу), метод-шаблон `parse()` обходит строки и вызывает виртуальный `parseRow(row)` |
| `TableLoader` (`include/TableLoader.hpp`, `src/TableLoader.cpp`) | Читает `tables_config.json`, создаёт фабрики таблиц, кэширует `shared_ptr` под мьютексом; в конструкторе **создаёт все таблицы и очищает помеченные `generated`** (полная регенерация выходов), `save_all()` — разовая запись изменённых файлов |
| `ParserRegistry` (`include/ParserRegistry.hpp`, `src/ParserRegistry.cpp`) | Реестр обработчиков: конструктор подключает их **в порядке зависимостей между таблицами**, `parse_all()` прогоняет все парсеры и вызывает `loader_.save_all()` |
| `handlers/*.cpp` (16 шт.) | Конкретные парсеры: по одному на пару «seed-сущность мира → prepared-таблицы» |
| `handlers/EquipmentTypeResolver.hpp` | Header-only helper (не парсер): русское значение «Тип экипировки» → английский `equipment_type` |

## tables_config.json — единый источник истины по таблицам

Ключ `tables_configs` → карта «имя таблицы → объект»:

- `path` — каталог CSV **с завершающим слэшем**; пути относительные
  (`../../database/prepared_data/`, `../../database/seed_data/`) и
  разрешаются от рабочего каталога процесса (соглашение — `build/src`);
  сам файл конфига известен по абсолютному `ATHANOR_CONFIG_PATH` (CMake);
- `delimiter` — разделитель (`,` у prepared, `;` у seed);
- `generated: true` — таблица полностью очищается и регенерируется при
  каждом запуске парсеров (флаг есть только у prepared-выходов);
- `columns` — упорядоченный список колонок: для prepared — фактические
  заголовки, для seed — логические имена позиций (реальные заголовки
  seed-файлов русские; парсеры обращаются к строкам по индексам).

Состав: 16 seed-таблиц (`athanor_*`, `pseudonor_*`, `training_prices`) и
29 prepared-выходов; из них 24 помечены `generated`, а `world`,
`equipment_type`, `world_artifact`, `item_stone`, `gem` — ручные или
вспомогательные (подробности — в [README `database/`](../../database/README.md)).

## Порядок парсинга

`ParserRegistry` подключает сначала `AthanorFractionParser` и
`PseudonorFractionParser`, и только затем все остальные. Причина: парсеры
существ/предметов/лошадей/заклинаний/навыков разрешают текстовые значения
(«фракция», «стихия», «редкость», «класс»…) через
`CsvTable::getOrCreateIdByName`, а та **создаёт строку-заглушку** (id +
name, прочие колонки пустые), если имени ещё нет. Чтобы заглушки не
заменяли полные строки, парсеры-владельцы справочников должны отработать
раньше остальных. `TrainingPriceParser` идёт последним (порядок
несущественных таблиц произволен).

Каталог `rarity`/`element`/`artifact_slot`/… вручную не заполняется —
строки создаются «на лету» по встречаемости значений в данных.

## Обработчики

| Обработчик | Seed → Prepared | Логика одной строкой |
|---|---|---|
| `AthanorFractionParser` | `athanor_fractions → fraction` | Копирует поля, числа через `extract_number`, `world_id=1` |
| `PseudonorFractionParser` | `pseudonor_fractions → fraction` | То же, `world_id=2` |
| `AthanorArtifactParser` | `athanor_artifacts → artifact` | `slot`/`rarity` → id по имени; `group_id` NULL |
| `PseudonorArtifactParser` | `pseudonor_artifacts → artifact` | `slot`/`group` → id; `rarity_id` NULL |
| `AthanorCreatureParser` | `athanor_creatures → creature`, `creature_habitation` | Список обитания из колонки «Место обитания», «Нейтрал» пропускается |
| `AthanorHorseParser` / `PseudonorHorseParser` | `*_horses → horse`, `horse_element` | Цена число + `cost_status` («normal» либо исходный текст); стихии через `/` |
| `AthanorItemParser` | `athanor_items → item_template`, `item_element`, `item_fraction` | Диапазон цены «a-b-c-d» → 4 строки (Шлем/Нагрудник/Поножи/Ботинки); «Любая» стихия → все id |
| `PseudonorItemParser` | `pseudonor_items → item_template`, `item_element`, `item_fraction`, `item_stone` | То же + камни «Имя (N)» → `item_stone(item_id, stone_id, count)` |
| `AthanorPotionParser` | `athanor_potions → potion` | Количество зелий из скобок названия |
| `AthanorSpellParser` / `PseudonorSpellParser` | `*_spells → spell`, `spell_element` | Стихии через `" + "`, тип → id |
| `AthanorSkillParser` | `athanor_skills → skill`, `skill_requirement`, `custom_skill_requirement` | Римская категория → число, ступень из имени; требование: известное имя → `skill_requirement`, иначе → `custom_skill_requirement` |
| `PseudonorSkillParser` | `pseudonor_skills → …` | Класс `"--"` → NULL; цена → `legendarium_cost`; `category`/`step` NULL |
| `PseudonorStoneParser` | `pseudonor_stones → stone` | Редкость → id |
| `TrainingPriceParser` | `training_prices → training_price` | Проход колонок без изменений |

## Точка входа

Точка входа — таргет `prepare` (`src/prepare_main.cpp`), который вызывает
`ParserRegistry().parse_all()`:

```bash
(cd build/src && ./prepare)
```

Запуск обязателен из `build/src`, чтобы относительные пути
`../../database/...` из `tables_config.json` указывали на каталоги
репозитория. Детерминированный прогон: при неизменных seed-данных
prepared-файлы воспроизводятся побайтово. После регенерации проверить
результат — `./database/validate.sh` (сравнивает счётчики таблиц с CSV
и целостность FK).

## Потребители результата

`prepared_data/*.csv` читает `repository::load_prepared_data()`
(`src/repository/init_db.cpp`): таблицы отбираются по подстроке
`prepared_data` в `path`, порядок загрузки — топологическая сортировка FK
схемы, разделитель в `load_csv` жёстко `,`. Имя файла складывается как
`path + <table_name> + .csv` — оно совпадает с именем таблицы БД.

## Зависимости и сборка

Внешние: `rapidcsv`, `nlohmann/json`, стандарт. Собственные:
`utils/string_utils` (`trim`/`split`/`extract_number`/`is_number_range`).
Включение заголовков каркаса — `<CsvTable.hpp>`, `<CsvParser.hpp>`,
`<TableLoader.hpp>`, `<ParserRegistry.hpp>`, `<handlers/...>` (PUBLIC
include-путь `parser/include`).

Всё линкуется в библиотеку `repo` (`REPO_SOURCES` в
`src/repository/CMakeLists.txt`), а та — в `bot` и `demo`. В этих бинарах
код парсеров присутствует, но не задействуется.
