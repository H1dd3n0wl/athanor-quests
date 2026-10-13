# src/game — игровая логика и правила

Слой чистой игровой логики между `model` (типы) и `repository` (доступ к
данным). Сервисы принимают на вход уже собранный агрегат
`model::CharacterSheet` и справочник `repository::Catalog` в RAM,
проверяют правила энциклопедии «Атанорские Миссии» и фиксируют результат
через `repository::CharacterDao`.

Каталог **не знает** про Telegram (`tgbot`), про `pqxx` напрямую
(соединение спрятано внутри DAO), про CSV-парсеры и миграции. Сюда не
входят мутации инвентаря «на лету» — экземпляры предметов создаёт
вызывающий код через DAO. Диагностика (`utils/logger`) тоже не
используется: вывод целиком на стороне `demo` и `bot`.

## Принципы

1. **Зависимости только вниз**: `model` + `repository`. Линковка
   `game PUBLIC model repo`.
2. **Enum-результаты вместо исключений**: `TrainingStatus`, `EquipStatus`,
   `ArtifactStatus`, `CharacterService::WalletStatus` — со
   структурами-контекстом (`TrainingCheck`, `EquipResult`). Единственное
   исключение — `createCharacter` бросает `std::invalid_argument` без
   `classId`.
3. **Проверка → действие (check-then-act)**: у каждого мутабельного
   метода есть пара «без изменения состояния» — `checkSkill`/`trainSkill`,
   `checkSpell`/`learnSpell`, `checkEquip`/`equip`. При отказе состояние не
   меняется.
4. **Мутация только через `CharacterDao`**, при этом `CharacterSheet` в
   том же вызове правится синхронно (без перечитывания из БД). Многострочные
   мутации пишутся одной транзакцией DAO (обучение, создание персонажа —
   «всё или ничего»); загрузка листа идёт одним заходом
   (`CharacterDao::loadSheetParts`).
5. **Правила со ссылкой на первоисточник**: гейтинг «Древнее мастерство»,
   ранги редкостей, цена маны по кругам, стартовые пакеты классов —
   формулировки энциклопедии, а не произвольные числа.
6. **Резолв справочников по имени там, где возможно** («Маг»,
   «Фундаментальный», «Атанор»), чтобы не завязываться на числовые id;
   исключение — жёсткие id классов в `ClassRules` (задокументированы
   ссылкой на `prepared_data/character_class.csv`).

## Состав

| Файл | Назначение |
|---|---|
| `CatalogQuery.hpp/.cpp` | Свободные функции поиска по 9 категориям справочника + `searchAll` (глобальный поиск) |
| `ClassRules.hpp/.cpp` | Производные правила: вражда семейств, пулы очков, сдвиги категорий, цена маны, имена требований к заклинаниям, пересчёт кругов и уровня |
| `CharacterService.hpp/.cpp` | Создание/загрузка листа, активный персонаж, выдача навыка ГМ, кошелёк, выдача предмета |
| `TrainingService.hpp/.cpp` | Обучение навыкам и заклинаниям: предпосылки, очки ветки, цена (рр/сс/L) |
| `EquipmentService.hpp/.cpp` | Надевание/снятие/замена предметов, гейтинг редкости «Древним мастерством» |
| `ArtifactService.hpp/.cpp` | Выдача и надевание артефактов в слоты с правилами не-дубликата и занятости слота |
| `CMakeLists.txt` | Цель `game` (явный список 6 `.cpp`) |

## Ключевой API

### `game::CharacterService`
```cpp
CharacterService(repository::CharacterDao&, const repository::Catalog&);
model::CharacterSheet createCharacter(const model::Character&);   // стартовый пакет + 1 очко, уровень 1
std::optional<CharacterSheet> loadSheet(int characterId) const;
std::vector<model::Character> charactersOf(int playerId) const;
std::optional<CharacterSheet> selectActive(int playerId, int characterId);
std::optional<CharacterSheet> activeSheet(int64_t telegramId) const;
bool grantSkillGm(CharacterSheet&, int skillId);                 // бесплатная выдача ГМ
WalletStatus adjustMoney(CharacterSheet&, Wallet, int delta);     // рр/сс/L, без минуса
int giveItem(CharacterSheet&, int templateId);                    // 0 — шаблона нет
// enum Wallet {Pp, Cc, L}; enum WalletStatus {Ok, WouldGoNegative, Unknown}
```

### `game::TrainingService`
```cpp
TrainingCheck checkSkill(const CharacterSheet&, int skillId) const;   // без изменения состояния
TrainingCheck trainSkill(CharacterSheet&, int skillId);
TrainingCheck checkSpell(const CharacterSheet&, int spellId) const;
TrainingCheck learnSpell(CharacterSheet&, int spellId);
// TrainingCheck: status, cost, currency, pointCost, effectiveCategory,
//                missingSkillIds, customRequirements; allowed(), needsGmApproval()
// TrainingStatus: Ok, AlreadyKnown, MissingPrerequisite, NotEnoughMoney,
//                 NotEnoughPoints, Unknown
```

Цена берётся из `training_price` по (мир, группа `basic`/`mage`,
категория, ступень); **строки цены нет — обучение бесплатное**. Атанор
платит рр, Псевдонор — Легендариумом (L), курс 1 сс = 2 рр применяется
только при обучении атанорского навыка в Псевдоноре.

### `game::EquipmentService`
```cpp
EquipResult checkEquip(const CharacterSheet&, int itemInstanceId) const;
EquipResult equip(CharacterSheet&, int itemInstanceId);   // замена занятого слота (replacedInstanceId)
bool unequip(CharacterSheet&, int equipmentSlotId);
int ancientMasteryLevel(const CharacterSheet&) const;     // «Древнее мастерство N», 0..5
// EquipStatus: Ok, UnknownItem, NotEquipment, NoSlot, UnknownSlot, ForbiddenRarity
```

Слот берётся из типа шаблона (`item_template.equipment_type_id` → имя →
`equipment_slot`). Проверка редкости действует только для предметов мира
Псевдонор: без «Древнего мастерства» доступна Редкая, далее «с
ограничениями» и запрет легендарных.

### `game::ArtifactService`
```cpp
ArtifactStatus give(CharacterSheet&, int artifactId);     // не-дубликат
ArtifactStatus equip(CharacterSheet&, int artifactId);    // слот шаблона должен быть свободен
ArtifactStatus unequip(CharacterSheet&, int artifactId);
// ArtifactStatus: Ok, UnknownArtifact, AlreadyOwned, NotOwned,
//                 AlreadyEquipped, SlotTaken, NotEquipped
```

### `game::CatalogQuery` (свободные функции)
`findItems`, `findCreatures`, `findFractions`, `findSkills`, `findSpells`,
`findArtifacts`, `findHorses`, `findStones`, `findPotions` — сравнение
запроса и с названием, и с описанием, регистронезависимо; `0` в фильтре =
«без ограничения», пустой запрос = вся категория. `searchAll(cat, query)`
возвращает `GlobalSearch` с результатами по всем 9 категориям и
`total()`. Указатели валидны, пока жив `Catalog`.

### `game::ClassRules`
- константы `kWarrior=1`, `kMage=2`, `kTech=3`, `kRogue=4` (сверяются с
  `database/prepared_data/character_class.csv`);
- `relation(nativeClassId, skillClassId)` → `Native/Foreign/Hostile`
  (вражда: Технарь↔Воин, Плут↔Маг);
- `pointPool(skillClassId)` — 15 у Мага, 10 у остальных;
- `pointCost(skillTypeId, basicTypeId)` — 1 только за «Основной»;
- `categoryShift(skill, relation, fundamentalTypeId)` — сдвиг эффективной
  категории в чужой/враждебной ветке;
- `spellManaCost(level)` — 1/3/6/10/15;
- `spellRequirementName(athanor, level, elementName)` — имя требования
  («N-ый круг магии Воздуха» / «Познание Воздуха N»);
- свободные `isCircleSkill(skill, catalog)`,
  `refreshCircles(sheet, catalog)` (заполняет `circleIds`),
  `refreshLevel(sheet)` (уровень = сумма очков веток).

## Связь с остальным кодом

Включают `game/*.hpp`: `src/demo_main.cpp`, `src/bot/BotApp.hpp` и все
фичевые модули бота (`character`, `training`, `inventory`, `artifacts`,
`assets`, `wiki`). `src/main.cpp`, `repository` и `model` не включают.

Экземпляры сервисов создаются с DI «DAO + Catalog»:

- в `BotApp` — члены `characters_`, `training_`, `equipment_`, `artifacts_`,
  раздаются регистраторам обработчиков;
- в `demo_main.cpp` — локальные объекты для демо-сцен.

После каждой мутации бот перерисовывает экран из обновлённого листа.

## Сборка

`src/game/CMakeLists.txt`: `add_library(game STATIC …)` (список исходников
явный), `target_include_directories(game PUBLIC` — корень каталога,
`target_link_libraries(game PUBLIC model repo)`. `pqxx` и `TgBot` в
исходниках каталога не встречаются.
