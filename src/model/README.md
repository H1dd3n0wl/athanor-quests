# src/model — доменные типы

Домен игры: структуры, описывающие мир «Атанорских Миссий» и состояние
игроков. Каталог не содержит ни строк I/O — ни файлов, ни PostgreSQL, ни
Telegram, ни логирования. Единственная его задача — предоставить типы,
которыми обмениваются все остальные слои.

## Состав

Каталог разделён на два слоя.

### `templates/` — справочные сущности мира (read-only)

Агрегаты-POD: только публичные поля со значениями по умолчанию, без
конструкторов и методов. Каждый тип — по одному заголовку, `.cpp` нет.
Заполняются `repository::loadCatalog()` из таблиц схемы V1 и живут в
RAM-кэше `repository::Catalog` в течение всего времени работы процесса.

| Файл | Сущность |
|---|---|
| `World.hpp` | Мир (1 = Атанор, 2 = Псевдонор) |
| `Rarity.hpp`, `Element.hpp`, `CharacterClass.hpp`, `SkillType.hpp`, `SpellType.hpp` | Простые справочники (id + name) |
| `EquipmentSlot.hpp`, `EquipmentType.hpp` | Слоты и типы экипировки (слот надевания резолвится по имени типа) |
| `ArtifactSlot.hpp`, `ArtifactGroup.hpp` | Слоты и группы артефактов |
| `Fraction.hpp` | Фракция мира: раса, числовые показатели, регион, столица, описание |
| `Creature.hpp` | Существо: уровень, дроб, описание, фракции обитания |
| `Horse.hpp` | Лошадь: цена/пометка цены, редкость, стихии |
| `ItemTemplate.hpp` | Шаблон предмета: цена, редкость, тип экипировки, стихии, страны продажи, требуемые камни |
| `Stone.hpp`, `Gem.hpp` | Камни-ингредиенты; `Gem` — справочник драгоценных камней (таблица пустая, игровой логикой не используется) |
| `Potion.hpp` | Зелье: количество из скобок названия, рецепт, эффект |
| `Spell.hpp` | Заклинание: тип, уровень, стихии, мир |
| `Skill.hpp` | Навык: класс, тип, цена Легендариумом, категория/ступень, DAG предпосылок, текстовые требования |
| `Artifact.hpp` | Артефакт: мир-источник, слот, редкость/группа, миры доступности |
| `TrainingPrice.hpp` | Сетка цены обучения: мир × группа (`basic`/`mage`) × категория × ступень → цена |

### `instances/` — игровое состояние

| Файл | Назначение |
|---|---|
| `Player.hpp` | Игрок = Telegram-аккаунт: `telegramId`, имя, активный персонаж |
| `Character.hpp` | Персонаж: привязки (мир/фракция/класс), имя, кэш-уровень, опыт, два баланса (`moneyPp`/`moneyCc`), Легендариум, мана, описание |
| `ItemInstance.hpp` | Экземпляр предмета: `templateId`, владелец, мир хранения, прочность (последние три — `std::optional`; `worldId` = `nullopt` — вне мира) |
| `CharacterSheet.hpp/.cpp` | Агрегат «персонаж в текущем мире»: `Character` + инвентарь + id навыков/заклинаний/артефактов/лошадей + слоты экипировки и артефактов + очки веток прокачки + `elsewhere` (имущество других миров). **Единственный тип каталога с методами** — поэтому библиотека `model` статическая (`.cpp` = `instances/CharacterSheet.cpp`) |

`CharacterSheet` — центральная сущность рантайма. Справочные записи в него
не копируются: навыки, заклинания, артефакты, лошади, круги и ветки хранятся
как **id**, сами шаблоны берутся из `repository::Catalog`; целиком в листе
лежат только `Character` и экземпляры предметов. Лист описывает персонажа в
**текущем мире**: имущество других миров собрано в `elsewhere`
(`std::vector<ElsewhereWorld>`, по записи на мир; `worldId = 0` — «вне
мира»), его раскладывает `game::CharacterService::fillSheet`. Ключевые
методы:

```cpp
bool hasSkill(int) const;  bool hasSpell(int) const;
bool hasArtifact(int) const;  bool hasHorse(int) const;
int maxMana() const;        // 10 × число кругов магии (правило энциклопедии)
int spentPoints() const;    // сумма потраченных очков по веткам = уровень
const ItemInstance* findItem(int instanceId) const;
const ItemInstance* itemInSlot(int equipmentSlotId) const;
bool isEquipped(int instanceId) const;
const ElsewhereWorld* elsewhereFor(int worldId) const;  // nullptr — пусто
```

Поля-кэши, заполняемые слоем `game`, а не самим листом:
`circleIds` (круги магии; считает `game::refreshCircles`),
`branchPoints` (потраченные очки по веткам; уровень = их сумма),
`pendingCircleChoice` (флаг для UI: маг ещё не выбрал начальный круг).

## Технологии

- только стандартная библиотека C++20 (`<string>`, `<optional>`,
  `<vector>`, `<map>`); сторонних зависимостей нет;
- `std::optional` как модель SQL `NULL`;
- наследование и абстрактные классы не используются;
- значение-хранение (`std::vector<ItemInstance>`) вместо указателей на
  внешние объекты — лист самодостаточен.

## Зависимости и связь с остальным кодом

Каталог ничего не включает из `repository`/`game`/`bot`. Включения
делаются кавычками с относительным путём от корня каталога:
`"templates/Skill.hpp"`, `"instances/CharacterSheet.hpp"` (PUBLIC
include-путь `src/model`).

Кто потребляет:

- `repository/dao/Catalog.hpp` — все 21 `templates/*.hpp` (контейнеры +
  id-индексы);
- `repository/dao/CharacterDao.hpp` — `instances/{Character,ItemInstance,Player}.hpp`;
- все `game`-сервисы и `game/ClassRules` — `instances/CharacterSheet.hpp`;
- `bot/views/sheet_view.hpp` — карточка персонажа в Telegram;
- транзитивно типы модели доступны в `repo`, `game`, `botlib`, `demo`, `bot`.

Загружаются в типы модели эти компоненты (см. README репозитория):
CSV-конвейер `parser/` → `database/prepared_data/*.csv` →
`repository::load_prepared_data()` (`COPY` в PostgreSQL) →
`repository::loadCatalog()` (справочники в RAM) и
`repository::CharacterDao` (игровое состояние) → `game::CharacterService::fillSheet`
(сборка `CharacterSheet`).

## Сборка

`src/model/CMakeLists.txt`: `add_library(model STATIC instances/CharacterSheet.cpp)`
— явный список исходников. Линкуется во все цели: `repo` (PUBLIC), `game`
(PUBLIC), далее транзитивно в `bot` и `demo`.
