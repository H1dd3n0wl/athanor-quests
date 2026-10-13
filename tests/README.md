# tests/ — юнит-тесты проекта

GoogleTest (v1.5.12, через `FetchContent` в `CMakeLists.txt`; системный пакет
приоритетнее). Включаются опцией `-DBUILD_TESTS=ON`, запуск — `ctest --test-dir build`
или напрямую `./build/tests/game_rules_test`.

## game_rules_test.cpp

Тесты правил слоя `src/game/`: `ClassRules`, `CatalogQuery`, `TrainingService`
(`checkSkill`/`checkSpell`) и `EquipmentService` (`checkEquip`,
`ancientMasteryLevel`). Справочники и лист персонажа собираются в памяти
(фикстуры `makeCatalog`/`makeSheet`), PostgreSQL не нужен: `CharacterDao`
создаётся в тестовом режиме (конструктор без аргументов) и никогда не вызывается —
проверяемые пути работают только по листу и `Catalog`.

Не покрыты мутации (`trainSkill`, `learnSpell`, `equip`/`unequip`): они пишут
через DAO и требуют живой БД — это территория `database/validate.sh`
(интеграционная проверка демо-сцен).
