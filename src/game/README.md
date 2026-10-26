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
| `ClassRules.hpp/.cpp` | Производные правила: вражда семейств, пулы очков (только Атанор), сдвиги категорий, цена маны, имена требований к заклинаниям, уровень совершенствования, пересчёт кругов и уровня |
| `CharacterService.hpp/.cpp` | Создание/загрузка листа, активный персонаж, выдача навыка ГМ, кошелёк, выдача предмета |
| `TrainingService.hpp/.cpp` | Обучение навыкам и заклинаниям: предпосылки, очки ветки, цена (рр/сс/L) |
| `EquipmentService.hpp/.cpp` | Надевание/снятие/замена предметов, обязательные навыки Псевдонорской экипировки (Древнее мастерство, Владение оружием, Абсолютное плутовское оружие, Физическая сила) |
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
Wallet worldWallet(const CharacterSheet&) const;                  // ходовая валюта мира (Pp/Cc)
DeathResult resurrect(CharacterSheet&);                           // гибель: рр по уровню ×5 (в Псевдоноре — вдвое меньше сс), минус разрешён
static int deathCost(int level);                                 // правило гибели (pure)
int giveItem(CharacterSheet&, int templateId);                    // 0 — шаблона нет
// enum Wallet {Pp, Cc, L}; enum WalletStatus {Ok, WouldGoNegative, Unknown}
// struct DeathResult {int cost; Wallet currency; bool wentNegative}
```

### `game::TrainingService`
```cpp
TrainingCheck checkSkill(const CharacterSheet&, int skillId) const;   // без изменения состояния
TrainingCheck trainSkill(CharacterSheet&, int skillId);
TrainingCheck checkSpell(const CharacterSheet&, int spellId) const;
TrainingCheck learnSpell(CharacterSheet&, int spellId);
// TrainingCheck: status, cost, currency, pointCost, effectiveCategory,
//                legendariumCost, missingSkillIds, customRequirements;
//                allowed(), needsGmApproval()
// TrainingStatus: Ok, AlreadyKnown, MissingPrerequisite, NotEnoughMoney,
//                 NotEnoughPoints, Unknown
```

Цена берётся из `training_price` по (мир, группа `basic`/`mage`,
категория, ступень); **строки цены нет — обучение бесплатное**. Валюта
привязана к миру персонажа: Атанор платит рр, Псевдонор — сс
(1 сс = 2 рр, конверсия с округлением вверх); древний «Основной»
навык Псевдонора платится cc по таблице цен Псевдонора (категория
сложности — `ClassRules::ancientBaseCategory`, во враждебной ветке +2)
плюс доплата Легендариумом (`legendariumCost`); очки прокачки тратятся
только за атанорские навыки («Основной» — 1).

### Правила кругов магии и маны

- Круг i-го уровня Атанорской стихии требует «(i−1)-ый круг той же
  стихии» (для i > 1, `skill_requirement`) и «i-й магический навык».
  «Познание стихии N» (Псевдонор) уже строит свою цепочку N−1 → N.
- Мана: максимум = 10 × число изученных кругов (`CharacterSheet::maxMana`);
  каждый новый круг мгновенно даёт свои 10 маны, не превышая новый
  максимум (`grantManaForNewCircles`).
- Валюта жёстко закреплена за миром: /wallet без суффикса пишёт в валюту
  мира персонажа (`worldWallet`), суффикс `l` — Легендариум.

### `game::EquipmentService`
```cpp
EquipResult checkEquip(const CharacterSheet&, int itemInstanceId) const;
EquipResult equip(CharacterSheet&, int itemInstanceId);   // замена занятого слота (replacedInstanceId)
bool unequip(CharacterSheet&, int equipmentSlotId);
int ancientMasteryLevel(const CharacterSheet&) const;     // «Древнее мастерство N», 0..5
// EquipStatus: Ok, UnknownItem, NotEquipment, NoSlot, UnknownSlot,
//              ForbiddenRarity, ForbiddenSkill (missingSkills)
```

Слот берётся из типа шаблона (`item_template.equipment_type_id` → имя →
`equipment_slot`). Проверки редкости и обязательных навыков действуют
только для предметов мира Псевдонор: без «Древнего мастерства» доступна
Редкая, далее «с ограничениями» и запрет легендарных. Помимо редкости
у предметов Псевдонора есть дополнительные обязательные навыки; в наборе
данных они распознаются только по названию/описанию предмета
(маркерам имени и слова о сложности/весе в описании):

| Навык | Когда требуется | Лестница |
|---|---|---|
| «Владение оружием N» | тип «Оружие» и «Щит» | та же, что у Древнего мастерства: Э→1, Л→2, М→3, Е→4 |
| «Абсолютное плутовское оружие» | плутовское оружие: имена с «Кинжал», плюс «Ядовитый Посох», «Посох Крови», «Кастет Пустоши», «Хлыст Могучего Океана» | достаточно навыка целиком |
| «Физическая сила N» | тяжёлое: «Огромный/Двуручный/Молот/Дубина» → 2, «Меч из металла Ядра Планеты» («невероятно сложен») → 3, «Щит (из метеоритного железа)» («Тяжелый») → 1 | N — ступень из маркеров |

При нескольких недостающих навыках возвращается `ForbiddenSkill` со
списком всех недостающих (`missingSkills`); в боте — «✗ нужны навыки: …».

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
- `pointCost(skillTypeId, basicTypeId)` — 1 только за «Основной»
  (применяется только к атанорским навыкам: древние очков не тратят);
- `perfectionLevel(sheet, catalog)` — уровень совершенствования:
  вычисляется по изученным древним «Основной»-навыкам (0 в начале,
  +1 за навык), хранится вне БД;
- `categoryShift(skill, relation, fundamentalTypeId)` — сдвиг эффективной
  категории в чужой/враждебной ветке;
- `spellManaCost(level)` — 1/3/6/10/15;
- `spellRequirementName(athanor, level, elementName)` — имя требования
  («N-ый круг магии Воздуха» / «Познание Воздуха N»);
- `ancientBaseCategory(name)` / `ancientStep(name)` — базовая категория
  цены древнего навыка (I/II по таблице цен Псевдонора) и ступень
  по суффиксу имени; вне таблицы цен — nullopt;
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
