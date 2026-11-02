// Юнит-тесты правил game/: ClassRules, CatalogQuery, TrainingService
// (checkSkill/checkSpell), EquipmentService (checkEquip/ancientMasteryLevel)
// и TravelService (переход к фракции, портал между измерениями с 15 уровня).
//
// Без БД: справочники собираются в памяти (makeCatalog), лист персонажа —
// makeSheet, CharacterDao создаётся в тестовом режиме (без соединения) —
// проверяемые пути в БД не обращаются. Мутации (trainSkill/equip/learnSpell)
// здесь не покрываются: они идут через DAO и требуют PostgreSQL.

#include <gtest/gtest.h>

#include "CatalogQuery.hpp"
#include "CharacterService.hpp"
#include "ClassRules.hpp"
#include "EquipmentService.hpp"
#include "SkillFamilies.hpp"
#include "TrainingService.hpp"
#include "TravelService.hpp"
#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"
#include "instances/CharacterSheet.hpp"
#include "templates/Skill.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace {

using game::ClassRelation;
using game::ClassRules;
using game::Currency;
using game::EquipStatus;
using game::TrainingStatus;
using game::TravelService;

// --- Фикстуры -----------------------------------------------------------------

// Справочник-минимум, достаточный для правил классов, обучения и экипировки.
// id устойчивы к порядку вставки — тесты ссылаются на них явно.
repository::Catalog makeCatalog() {
    repository::Catalog cat;

    cat.worlds = {{1, "Атанор"}, {2, "Псевдонор"}};
    cat.classes = {{1, "Воин"}, {2, "Маг"}, {3, "Технарь"}, {4, "Плут"}};
    cat.skillTypes = {{1, "Фундаментальный"},
                      {2, "Основной"},
                      {3, "Дополнительный"}};
    cat.elements = {{1, "Воздух"}, {2, "Вода"}};
    cat.rarities = {{1, "Обычная"},   {2, "Редкая"},    {3, "Эпическая"},
                    {4, "Легендарная"}, {5, "Мифическая"}, {6, "Единственная"}};
    // Тип экипировки «Other» намеренно без одноимённого слота.
    cat.equipmentTypes = {{1, "Шлем"}, {2, "Оружие"}, {3, "Other"},
                          {4, "Щит"}};
    cat.equipmentSlots = {{1, "Шлем"}, {2, "Оружие"}, {3, "Щит"}};

    // Фракции: по паре в Атаноре и одна в Псевдоноре — проверки перехода
    // к стране и валидации «фракция принадлежит миру назначения».
    cat.fractions = {{.id = 401, .worldId = 1, .name = "Таранон",
                      .race = "Люди"},
                     {.id = 402, .worldId = 1, .name = "Сентор",
                      .race = "Союз фракций"},
                     {.id = 403, .worldId = 2, .name = "Инфернополь",
                      .race = "Темные маги"}};

    // Навыки: атанорские (мир 1) и псевдонорские (мир 2, цена в L).
    model::Skill talent{.id = 101, .worldId = 1, .name = "Удар",
                        .classId = 1, .typeId = 1, .category = 1, .step = 0};
    model::Skill basic{.id = 102,     .worldId = 1,  .name = "Мощный удар",
                       .classId = 1,   .typeId = 2,   .category = 1, .step = 1,
                       .requiredSkillIds = {101}};
    model::Skill circle1{.id = 103,  .worldId = 1, .name = "1-ый круг магии Воздуха",
                         .classId = 2, .typeId = 2, .category = 1, .step = 0};
    model::Skill pseudonor{.id = 104, .worldId = 2, .name = "Удар тени",
                           .typeId = 3, .legendariumCost = 3};
    model::Skill additional{.id = 105, .worldId = 1, .name = "Ремонт",
                            .classId = 1, .typeId = 3};
    model::Skill mastery1{.id = 106, .worldId = 2, .name = "Древнее мастерство 1",
                          .typeId = 3, .legendariumCost = 1};
    model::Skill mastery2{.id = 107, .worldId = 2, .name = "Древнее мастерство 2",
                          .typeId = 3, .legendariumCost = 2};
    model::Skill mastery3{.id = 108, .worldId = 2, .name = "Древнее мастерство 3",
                          .typeId = 3, .legendariumCost = 3};
    // Некорректный суффикс после префикса — в уровень мастерства не идёт.
    model::Skill masteryBad{.id = 109, .worldId = 2,
                            .name = "Древнее мастерство Q", .typeId = 3};
    // Уровень выше 5 — выходит за границы правила 1..5.
    model::Skill masteryHigh{.id = 117, .worldId = 2,
                             .name = "Древнее мастерство 6", .typeId = 3};
    model::Skill knowledge1{.id = 110, .worldId = 2,
                            .name = "Познание Воздуха 1",
                            .classId = 2, .typeId = 2, .legendariumCost = 2};
    model::Skill mageNonCircle{.id = 111, .worldId = 1, .name = "Чародейство",
                               .classId = 2, .typeId = 2, .category = 2,
                               .step = 0};
    // Базовый навык без строки в training_price — обучение бесплатно.
    model::Skill noPriceRow{.id = 112, .worldId = 1, .name = "Забытый навык",
                            .classId = 1, .typeId = 2, .category = 2,
                            .step = 3};
    model::Skill withCustom{.id = 113, .worldId = 1, .name = "Редкий талант",
                            .typeId = 3,
                            .customRequirements = {"Нужно одобрение гейммастера"}};
    model::Skill circle3Air{.id = 114, .worldId = 1,
                            .name = "3-ий круг магии Воздуха",
                            .classId = 2, .typeId = 2, .category = 1, .step = 2};
    model::Skill circle3Water{.id = 115, .worldId = 1,
                              .name = "3-ий круг магии Воды",
                              .classId = 2, .typeId = 2, .category = 1, .step = 2};
    model::Skill knowledge2Water{.id = 116, .worldId = 2,
                                 .name = "Познание Воды 2",
                                 .classId = 2, .typeId = 2, .legendariumCost = 2};
    // Древний «Основной» категории I, ступень 1 (идёт по правилам цен).
    model::Skill might1{.id = 118, .worldId = 2, .name = "Физическая сила 1",
                        .classId = 1, .typeId = 2, .legendariumCost = 1};
    // Обязательные навыки предметов Псевдонора (см. EquipmentService).
    model::Skill weaponMastery1{.id = 119, .worldId = 2,
                                .name = "Владение оружием 1", .classId = 1,
                                .typeId = 3};
    model::Skill weaponMastery2{.id = 120, .worldId = 2,
                                .name = "Владение оружием 2", .classId = 1,
                                .typeId = 3};
    model::Skill rogueWeapon{.id = 121, .worldId = 1,
                             .name = "Абсолютное плутовское оружие",
                             .classId = 4, .typeId = 2};
    model::Skill might2{.id = 122, .worldId = 2, .name = "Физическая сила 2",
                        .classId = 1, .typeId = 2, .legendariumCost = 3};
    cat.skills = {talent,  basic,  circle1,     pseudonor, additional,
                  mastery1, mastery2, mastery3, masteryBad, masteryHigh,
                  knowledge1, mageNonCircle, noPriceRow, withCustom,
                  circle3Air, circle3Water, knowledge2Water, might1,
                  weaponMastery1, weaponMastery2, rogueWeapon, might2};

    // Цены: сетка basic/mage по категориям и ступеням (мир Атанора) плюс
    // строки Псевдонора для древних навыков (полная таблица — в seed).
    cat.trainingPrices = {{1, 1, "basic", 1, 0, 10},
                          {2, 1, "basic", 1, 1, 20},
                          {3, 1, "mage", 1, 0, 100},
                          {4, 2, "basic", 1, 1, 250},
                          {5, 2, "basic", 2, 1, 375},
                          {6, 2, "basic", 2, 2, 575},
                          {7, 2, "basic", 3, 1, 500},
                          {8, 2, "basic", 4, 1, 625}};

    // Заклинания: атанорские круги и псевдонорское Познание.
    cat.spells = {{.id = 201, .worldId = 1, .name = "Удар ветра",
                   .spellTypeId = 1, .level = 1, .elementIds = {1}},
                  {.id = 202, .worldId = 1, .name = "Ледяная стрела",
                   .spellTypeId = 1, .level = 3, .elementIds = {1, 2}},
                  {.id = 203, .worldId = 2, .name = "Познание воды",
                   .spellTypeId = 1, .level = 2, .elementIds = {2}}};

    cat.items = {
        {.id = 301, .worldId = 1, .name = "Стальной меч", .rarityId = 2,
         .equipmentTypeId = 2, .description = "Прочный меч"},
        {.id = 302, .worldId = 2, .name = "Меч тени", .rarityId = 3,
         .equipmentTypeId = 2},
        {.id = 303, .worldId = 2, .name = "Клинок легенды", .rarityId = 4,
         .equipmentTypeId = 2},
        {.id = 304, .worldId = 2, .name = "Кожаный капюшон", .rarityId = 2,
         .equipmentTypeId = 1},
        {.id = 305, .worldId = 1, .name = "Зелье лечения", .rarityId = 1},
        {.id = 306, .worldId = 1, .name = "Чудо-бутылка", .rarityId = 1,
         .equipmentTypeId = 3},
        // Плутовское (307), тяжёлое оружие (308, 310), тяжёлый щит (309).
        {.id = 307, .worldId = 2, .name = "Кинжал теней", .rarityId = 2,
         .equipmentTypeId = 2},
        {.id = 308, .worldId = 2, .name = "Двуручный Молот", .rarityId = 2,
         .equipmentTypeId = 2},
        {.id = 309, .worldId = 2, .name = "Щит (из метеоритного железа)",
         .rarityId = 2, .equipmentTypeId = 4},
        {.id = 310, .worldId = 2, .name = "Огромный Кинжал", .rarityId = 2,
         .equipmentTypeId = 2},
    };

    cat.buildIndexes();
    return cat;
}

// Единый экземпляр справочника: сервисы держат const& и переживают тесты.
const repository::Catalog& testCatalog() {
    static const repository::Catalog cat = makeCatalog();
    return cat;
}

// Воин в Атаноре с полным инвентарём (экземпляры 1..11 → шаблоны 301..310,
// 999).
model::CharacterSheet makeSheet() {
    model::CharacterSheet sheet;
    sheet.character.id = 1;
    sheet.character.worldId = 1;
    sheet.character.classId = 1;  // Воин
    sheet.character.name = "Тестовый воин";
    sheet.character.moneyPp = 1000;
    sheet.items = {
        {.id = 1, .templateId = 301, .ownerId = 1, .worldId = 1},
        {.id = 2, .templateId = 302, .ownerId = 1, .worldId = 1},
        {.id = 3, .templateId = 303, .ownerId = 1, .worldId = 1},
        {.id = 4, .templateId = 304, .ownerId = 1, .worldId = 1},
        {.id = 5, .templateId = 305, .ownerId = 1, .worldId = 1},
        {.id = 6, .templateId = 306, .ownerId = 1, .worldId = 1},
        // Плутовское (8), тяжёлое оружие (9, 11), тяжёлый щит (10).
        {.id = 7, .templateId = 999, .ownerId = 1, .worldId = 1},
        {.id = 8, .templateId = 307, .ownerId = 1, .worldId = 1},
        {.id = 9, .templateId = 308, .ownerId = 1, .worldId = 1},
        {.id = 10, .templateId = 309, .ownerId = 1, .worldId = 1},
        {.id = 11, .templateId = 310, .ownerId = 1, .worldId = 1},
    };
    return sheet;
}

// Есть ли id в списке.
bool contains(const std::vector<int>& ids, int id) {
    for (const int v : ids)
        if (v == id) return true;
    return false;
}

}  // namespace

// --- ClassRules ----------------------------------------------------------------

TEST(ClassRulesTest, RelationNativeForeignHostile) {
    EXPECT_EQ(ClassRules::relation(1, 1), ClassRelation::Native);
    EXPECT_EQ(ClassRules::relation(2, 2), ClassRelation::Native);
    // Вражда симметрична: Технарь<->Воин, Плут<->Маг.
    EXPECT_EQ(ClassRules::relation(1, 3), ClassRelation::Hostile);
    EXPECT_EQ(ClassRules::relation(3, 1), ClassRelation::Hostile);
    EXPECT_EQ(ClassRules::relation(2, 4), ClassRelation::Hostile);
    EXPECT_EQ(ClassRules::relation(4, 2), ClassRelation::Hostile);
    // Прочие пары — чужая ветка.
    EXPECT_EQ(ClassRules::relation(1, 2), ClassRelation::Foreign);
    EXPECT_EQ(ClassRules::relation(1, 4), ClassRelation::Foreign);
    EXPECT_EQ(ClassRules::relation(2, 1), ClassRelation::Foreign);
    EXPECT_EQ(ClassRules::relation(0, 1), ClassRelation::Foreign);
}

TEST(ClassRulesTest, PointPoolMageFifteenOthersTen) {
    EXPECT_EQ(ClassRules::pointPool(ClassRules::kMage), 15);
    EXPECT_EQ(ClassRules::pointPool(ClassRules::kWarrior), 10);
    EXPECT_EQ(ClassRules::pointPool(ClassRules::kTech), 10);
    EXPECT_EQ(ClassRules::pointPool(ClassRules::kRogue), 10);
}

TEST(ClassRulesTest, PointCostOnlyForBasicType) {
    EXPECT_EQ(ClassRules::pointCost(2, 2), 1);  // Основной
    EXPECT_EQ(ClassRules::pointCost(1, 2), 0);  // Фундаментальный
    EXPECT_EQ(ClassRules::pointCost(3, 2), 0);  // Дополнительный
    // Нет типа «Основной» в справочнике — ни один навык не стоит очков.
    EXPECT_EQ(ClassRules::pointCost(2, 0), 0);
}

TEST(ClassRulesTest, CategoryShiftTable) {
    const int fundamental = 1;
    // Маг: сдвиг не зависит от типа навыка.
    model::Skill mageSkill;
    mageSkill.classId = ClassRules::kMage;
    EXPECT_EQ(ClassRules::categoryShift(mageSkill, ClassRelation::Native,
                                        fundamental),
              0);
    EXPECT_EQ(ClassRules::categoryShift(mageSkill, ClassRelation::Foreign,
                                        fundamental),
              1);
    EXPECT_EQ(ClassRules::categoryShift(mageSkill, ClassRelation::Hostile,
                                        fundamental),
              2);
    // Талант (Фундаментальный): +2 чужой, +4 враждебный.
    model::Skill talent;
    talent.typeId = fundamental;
    EXPECT_EQ(ClassRules::categoryShift(talent, ClassRelation::Native,
                                        fundamental),
              0);
    EXPECT_EQ(ClassRules::categoryShift(talent, ClassRelation::Foreign,
                                        fundamental),
              2);
    EXPECT_EQ(ClassRules::categoryShift(talent, ClassRelation::Hostile,
                                        fundamental),
              4);
    // Базовый навык: +1 чужой, +3 враждебный.
    model::Skill basic;
    basic.typeId = 2;
    EXPECT_EQ(ClassRules::categoryShift(basic, ClassRelation::Foreign,
                                        fundamental),
              1);
    EXPECT_EQ(ClassRules::categoryShift(basic, ClassRelation::Hostile,
                                        fundamental),
              3);
}

TEST(ClassRulesTest, SpellManaCostTable) {
    EXPECT_EQ(ClassRules::spellManaCost(1), 1);
    EXPECT_EQ(ClassRules::spellManaCost(2), 3);
    EXPECT_EQ(ClassRules::spellManaCost(3), 6);
    EXPECT_EQ(ClassRules::spellManaCost(4), 10);
    EXPECT_EQ(ClassRules::spellManaCost(5), 15);
    EXPECT_EQ(ClassRules::spellManaCost(0), 0);
    EXPECT_EQ(ClassRules::spellManaCost(6), 0);
}

TEST(ClassRulesTest, SpellRequirementName) {
    EXPECT_EQ(ClassRules::spellRequirementName(true, 1, "Воздух"),
              "1-ый круг магии Воздуха");
    EXPECT_EQ(ClassRules::spellRequirementName(true, 3, "Вода"),
              "3-ий круг магии Воды");
    // Уровень вне 1..5 — требования нет.
    EXPECT_EQ(ClassRules::spellRequirementName(true, 6, "Воздух"),
              std::nullopt);
    // Неизвестная стихия — нет ни требования, ни склонения.
    EXPECT_EQ(ClassRules::spellRequirementName(true, 1, "Лёд"),
              std::nullopt);
    // Псевдонор: «Познание <стихия> N».
    EXPECT_EQ(ClassRules::spellRequirementName(false, 2, "Воздух"),
              "Познание Воздуха 2");
}

TEST(ClassRulesTest, IsCircleSkill) {
    const repository::Catalog& cat = testCatalog();
    // id 103 — «1-ый круг магии Воздуха», 110 — «Познание Воздуха 1».
    EXPECT_TRUE(game::isCircleSkill(cat.skills[2], cat));   // 103
    EXPECT_TRUE(game::isCircleSkill(*repository::byId(
                     cat.skills, cat.skillIdx, 110), cat));
    // Магический навык без «круга» и «Познания» — не круг.
    EXPECT_FALSE(game::isCircleSkill(*repository::byId(
                     cat.skills, cat.skillIdx, 111), cat));
    // Навык другого класса — не круг, даже с подходящим именем.
    model::Skill fake;
    fake.name = "1-ый круг магии Воздуха";
    fake.classId = 1;
    fake.typeId = 2;
    EXPECT_FALSE(game::isCircleSkill(fake, cat));
    // Талант Воина (101) — не круг, хотя тип и класс корректны.
    EXPECT_FALSE(game::isCircleSkill(*repository::byId(
                     cat.skills, cat.skillIdx, 101), cat));
}

TEST(ClassRulesTest, RefreshCirclesAndPendingChoice) {
    const repository::Catalog& cat = testCatalog();
    // Маг без кругов ждёт выбора начального круга.
    model::CharacterSheet mage = makeSheet();
    mage.character.classId = 2;
    game::refreshCircles(mage, cat);
    EXPECT_TRUE(mage.circleIds.empty());
    EXPECT_TRUE(mage.pendingCircleChoice);

    // Выучен круг — выбор сделан.
    mage.skillIds = {103};
    game::refreshCircles(mage, cat);
    EXPECT_EQ(mage.circleIds, (std::vector<int>{103}));
    EXPECT_FALSE(mage.pendingCircleChoice);

    // Магический навык, не круг, — выбор всё ещё нужен.
    mage.skillIds = {111};
    game::refreshCircles(mage, cat);
    EXPECT_TRUE(mage.circleIds.empty());
    EXPECT_TRUE(mage.pendingCircleChoice);

    // Не-Маг никогда не ждёт выбор круга.
    model::CharacterSheet warrior = makeSheet();
    game::refreshCircles(warrior, cat);
    EXPECT_FALSE(warrior.pendingCircleChoice);
}

// Базовая категория цены древнего навыка по префиксу имени и ступень
// по суффиксу (Pseudonor/Skills.tex, таблица «Цены»).
TEST(ClassRulesTest, AncientBaseCategoryAndStepFromName) {
    // Категория I: физическая сила, эксперт по магии, мастер зельеварения.
    EXPECT_EQ(ClassRules::ancientBaseCategory("Физическая сила 3").value_or(-1), 1);
    EXPECT_EQ(ClassRules::ancientBaseCategory("Эксперт по магии 1").value_or(-1), 1);
    EXPECT_EQ(ClassRules::ancientBaseCategory("Мастер зельеварения 5").value_or(-1), 1);
    // Категория II: остальные веточные древние навыки.
    EXPECT_EQ(ClassRules::ancientBaseCategory("Владение оружием 2").value_or(-1), 2);
    EXPECT_EQ(ClassRules::ancientBaseCategory("Сопротивление магии 4").value_or(-1), 2);
    EXPECT_EQ(ClassRules::ancientBaseCategory("Познание Воды 1").value_or(-1), 2);
    EXPECT_EQ(ClassRules::ancientBaseCategory("Мастер зачарований 5").value_or(-1), 2);
    EXPECT_EQ(ClassRules::ancientBaseCategory("Сверхсила 3").value_or(-1), 2);
    EXPECT_EQ(ClassRules::ancientBaseCategory("Истинная скрытность 2").value_or(-1), 2);
    EXPECT_EQ(ClassRules::ancientBaseCategory("Сопротивление плута 1").value_or(-1), 2);
    // Вне таблицы цен — nullopt: платится только Легендариум.
    EXPECT_FALSE(ClassRules::ancientBaseCategory("Древнее мастерство 1").has_value());
    EXPECT_FALSE(ClassRules::ancientBaseCategory("Древняя подготовка").has_value());
    // Ступень из суффикса имени; без номера — nullopt.
    EXPECT_EQ(ClassRules::ancientStep("Познание Воды 2").value_or(-1), 2);
    EXPECT_EQ(ClassRules::ancientStep("Физическая сила 5").value_or(-1), 5);
    EXPECT_FALSE(ClassRules::ancientStep("Древняя подготовка").has_value());
    EXPECT_FALSE(ClassRules::ancientStep("Древнее мастерство Q").has_value());
}

// Уровень совершенствования: считаются только древние «Основной»-
// навыки; атанорские и древние «Дополнительный» не в счёт. Показатель
// для любого персонажа, независимо от мира рождения.
TEST(ClassRulesTest, PerfectionLevelCountsAncientBasicSkills) {
    const repository::Catalog& cat = testCatalog();
    model::CharacterSheet sheet = makeSheet();  // Воин из Атанора
    sheet.skillIds = {102, 104, 106};  // атанорский «Осн.» + древние «Доп.»
    EXPECT_EQ(game::ClassRules::perfectionLevel(sheet, cat), 0);
    sheet.skillIds.push_back(110);  // «Познание Воздуха 1» — древний «Осн.»
    EXPECT_EQ(game::ClassRules::perfectionLevel(sheet, cat), 1);
    sheet.skillIds.push_back(102);  // атмосферный повтор не должен считаться
    EXPECT_EQ(game::ClassRules::perfectionLevel(sheet, cat), 1);
}

TEST(ClassRulesTest, RefreshLevelIsBranchPointsSum) {
    model::CharacterSheet sheet = makeSheet();
    sheet.character.level = 1;
    sheet.branchPoints = {{1, 3}, {3, 1}};
    game::refreshLevel(sheet);
    EXPECT_EQ(sheet.character.level, 4);
    EXPECT_EQ(sheet.spentPoints(), 4);
}

// Правило common.tex: при создании Маг получает возможность изучить
// три круга магии первого уровня (bot/character.cpp, Session::newCharCircles).
TEST(ClassRulesTest, InitialCircleBudgetIsThree) {
    EXPECT_EQ(ClassRules::kInitialCircles, 3);
}

// Правило «Экономики АМ»: смерть отнимает уровень × 5 рр; статическая
// формула CharacterService::deathCost (списание — resurrect).
TEST(CharacterServiceRuleTest, DeathCostIsFivePerLevel) {
    EXPECT_EQ(game::CharacterService::deathCost(1), 5);
    EXPECT_EQ(game::CharacterService::deathCost(10), 50);
    EXPECT_EQ(game::CharacterService::deathCost(45), 225);
}

// Ходовая валюта привязана к миру: Атанор — рр (Pp), Псевдонор — сс (Cc).
TEST(CharacterServiceRuleTest, WorldWalletFollowsWorld) {
    static repository::CharacterDao testDao;  // без соединения
    const game::CharacterService chars(testDao, testCatalog());

    model::CharacterSheet athanor = makeSheet();  // worldId = 1 (Атанор)
    EXPECT_EQ(chars.worldWallet(athanor), game::CharacterService::Wallet::Pp);

    athanor.character.worldId = 2;  // Псевдонор
    EXPECT_EQ(chars.worldWallet(athanor), game::CharacterService::Wallet::Cc);
}

// --- TravelService -------------------------------------------------------------

// Портальный порог (после выбора измерения, до поиска фракции): гейт
// применяется только к чужому миру — смена страны внутри своего мира
// доступна с любого уровня.
TEST(TravelServiceTest, PortalGateOnlyForOtherWorld) {
    static repository::CharacterDao testDao;  // без соединения
    const repository::Catalog& cat = testCatalog();
    const game::CharacterService chars(testDao, cat);
    const game::TravelService travel(testDao, cat, chars);

    model::CharacterSheet sheet = makeSheet();
    sheet.character.level = 1;
    EXPECT_EQ(travel.checkPortal(sheet, 1), TravelService::Status::Ok);
    EXPECT_EQ(travel.checkPortal(sheet, 2), TravelService::Status::LevelTooLow);
    sheet.character.level = TravelService::kPortalLevel;
    EXPECT_EQ(travel.checkPortal(sheet, 2), TravelService::Status::Ok);
    // Неизвестный мир — ошибка данных, а не правило уровня.
    EXPECT_EQ(travel.checkPortal(sheet, 999),
              TravelService::Status::UnknownWorld);
    sheet.character.level = 1;
    EXPECT_EQ(travel.checkPortal(sheet, 999),
              TravelService::Status::UnknownWorld);
}

// Полная проверка перехода: фракция обязана принадлежать миру назначения,
// свой мир не требует портала. В нормальном сценарии бота FractionMismatch
// невозможен (поиск ограничен выбранным измерением) — это валидация
// недоверенного входа (callback-данных) на границе game-слоя.
TEST(TravelServiceTest, FractionMustBelongToDestinationWorld) {
    static repository::CharacterDao testDao;
    const repository::Catalog& cat = testCatalog();
    const game::CharacterService chars(testDao, cat);
    const game::TravelService travel(testDao, cat, chars);

    model::CharacterSheet sheet = makeSheet();
    sheet.character.level = TravelService::kPortalLevel;
    // Чужой мир при открытом портале и корректной фракции.
    EXPECT_EQ(travel.check(sheet, 2, 403), TravelService::Status::Ok);
    // Фракция своего мира (или неизвестная) при переходе в чужой — расхождение.
    EXPECT_EQ(travel.check(sheet, 2, 401), TravelService::Status::FractionMismatch);
    EXPECT_EQ(travel.check(sheet, 2, 999), TravelService::Status::FractionMismatch);
    // Свой мир: портал не нужен даже на 1 уровне, чужая фракция — отказ.
    sheet.character.level = 1;
    EXPECT_EQ(travel.check(sheet, 1, 402), TravelService::Status::Ok);
    EXPECT_EQ(travel.check(sheet, 1, 403), TravelService::Status::FractionMismatch);
    EXPECT_EQ(travel.check(sheet, 999, 401), TravelService::Status::UnknownWorld);
}

// Персонаж уже состоит во фракции — повторный «переход» в неё отклоняется.
TEST(TravelServiceTest, SameFractionRefused) {
    static repository::CharacterDao testDao;
    const repository::Catalog& cat = testCatalog();
    const game::CharacterService chars(testDao, cat);
    const game::TravelService travel(testDao, cat, chars);

    model::CharacterSheet sheet = makeSheet();
    sheet.character.level = 1;
    sheet.character.fractionId = 402;  // Сентор, Атанор
    EXPECT_EQ(travel.check(sheet, 1, 402), TravelService::Status::SameFraction);
    // Другая страна своего мира — переход возможен.
    EXPECT_EQ(travel.check(sheet, 1, 401), TravelService::Status::Ok);
    // Фракция без принадлежности (персонаж «нейтрал») — переход возможен.
    sheet.character.fractionId.reset();
    EXPECT_EQ(travel.check(sheet, 1, 402), TravelService::Status::Ok);
}

// Отказы travel() не мутируют ни БД, ни лист (Ok-путь пишет через DAO —
// территория интеграционных проверок demo/sim).
TEST(TravelServiceTest, TravelRefusalsDoNotMutateSheet) {
    static repository::CharacterDao testDao;
    const repository::Catalog& cat = testCatalog();
    const game::CharacterService chars(testDao, cat);
    game::TravelService travel(testDao, cat, chars);

    model::CharacterSheet sheet = makeSheet();
    sheet.character.level = 1;
    sheet.character.fractionId = 402;
    EXPECT_EQ(travel.travel(sheet, 2, 403), TravelService::Status::LevelTooLow);
    EXPECT_EQ(travel.travel(sheet, 1, 402), TravelService::Status::SameFraction);
    EXPECT_EQ(travel.travel(sheet, 999, 401),
              TravelService::Status::UnknownWorld);
    EXPECT_EQ(travel.travel(sheet, 1, 403),
              TravelService::Status::FractionMismatch);
    EXPECT_EQ(sheet.character.worldId, 1);       // мир не изменился
    EXPECT_EQ(sheet.character.fractionId, 402);  // фракция не изменилась
}

// «Что останется» перед переходом: вещи, артефакты и лошади текущего мира.
TEST(TravelServiceTest, LeftBehindCountsProperty) {
    static repository::CharacterDao testDao;
    const repository::Catalog& cat = testCatalog();
    const game::CharacterService chars(testDao, cat);
    const game::TravelService travel(testDao, cat, chars);

    model::CharacterSheet sheet = makeSheet();  // 11 экземпляров вещей
    sheet.artifactIds = {1, 2};
    sheet.horseIds = {3};
    const TravelService::LeftBehind left = travel.leftBehind(sheet);
    EXPECT_EQ(left.items, 11);
    EXPECT_EQ(left.artifacts, 2);
    EXPECT_EQ(left.horses, 1);
    EXPECT_TRUE(left.any());

    sheet.items.clear();
    sheet.artifactIds.clear();
    sheet.horseIds.clear();
    EXPECT_FALSE(travel.leftBehind(sheet).any());
}

// Артефакт принадлежит персонажу целиком: оставленный за порталом он не
// виден в текущем мире, но повторно выдать его нельзя.
TEST(TravelServiceTest, ArtifactOwnedInAnotherWorldIsNotDuplicated) {
    model::CharacterSheet sheet = makeSheet();
    sheet.artifactIds.clear();
    model::ElsewhereWorld other;
    other.worldId = 2;
    other.artifactIds = {7};
    sheet.elsewhere.push_back(other);

    EXPECT_FALSE(sheet.hasArtifact(7));
    EXPECT_TRUE(sheet.ownsArtifactAnywhere(7));
    EXPECT_FALSE(sheet.ownsArtifactAnywhere(8));
}

// --- CatalogQuery --------------------------------------------------------------

TEST(CatalogQueryTest, FindItemsMatchesNameAndDescription) {
    const repository::Catalog& cat = testCatalog();
    // Регистронезависимо: «МЕЧ» находит «Стальной меч» и «Меч тени»;
    // «Прочный» находится только по описанию 301.
    EXPECT_EQ(game::findItems(cat, "МЕЧ").size(), 2u);
    EXPECT_EQ(game::findItems(cat, "прочный").size(), 1u);
    EXPECT_EQ(game::findItems(cat, "Броня").size(), 0u);
}

TEST(CatalogQueryTest, FindItemsEmptyQueryReturnsAll) {
    const repository::Catalog& cat = testCatalog();
    EXPECT_EQ(game::findItems(cat, "").size(), cat.items.size());
}

TEST(CatalogQueryTest, FindItemsWorldAndRarityFilters) {
    const repository::Catalog& cat = testCatalog();
    EXPECT_EQ(game::findItems(cat, "", {.worldId = 2}).size(), 7u);   // 302-304, 307-310
    EXPECT_EQ(game::findItems(cat, "", {.rarityId = 2}).size(), 6u);  // 301,304,307-310
    // Фильтры сочетаются с запросом: «меч» только в мире 2 — это 302.
    EXPECT_EQ(game::findItems(cat, "меч", {.worldId = 2}).size(), 1u);
}

TEST(CatalogQueryTest, FindSkillsFilters) {
    const repository::Catalog& cat = testCatalog();
    const auto warriorSkills = game::findSkills(cat, "", {.classId = 1});
    // Навыки Воина есть, навык без класса проходит любой фильтр,
    // навыки Мага — отсеяны.
    bool hasWarrior = false;
    bool hasClassless = false;
    bool hasMage = false;
    for (const auto* skill : warriorSkills) {
        if (skill->id == 101) hasWarrior = true;
        if (skill->id == 104) hasClassless = true;
        if (skill->id == 103) hasMage = true;
    }
    EXPECT_TRUE(hasWarrior);
    EXPECT_TRUE(hasClassless);
    EXPECT_FALSE(hasMage);

    // По типу: «Фундаментальный» — только талант 101.
    const auto talents = game::findSkills(cat, "", {.typeId = 1});
    ASSERT_EQ(talents.size(), 1u);
    EXPECT_EQ(talents[0]->id, 101);
}

TEST(CatalogQueryTest, FindSpellsLevelFilter) {
    const repository::Catalog& cat = testCatalog();
    EXPECT_EQ(game::findSpells(cat, "", {.level = 1}).size(), 1u);
    EXPECT_EQ(game::findSpells(cat, "ветра").size(), 1u);
    EXPECT_EQ(game::findSpells(cat, "воды").size(), 1u);
}

TEST(CatalogQueryTest, SearchAllSumsCategories) {
    const repository::Catalog& cat = testCatalog();
    const game::GlobalSearch all = game::searchAll(cat, "");
    EXPECT_EQ(all.total(),
              cat.items.size() + cat.skills.size() + cat.spells.size() +
                  cat.fractions.size());
    EXPECT_EQ(all.items.size(), cat.items.size());
    EXPECT_EQ(all.fractions.size(), cat.fractions.size());

    // «магии» — только в именах трёх кругов (103, 114, 115).
    const game::GlobalSearch circles = game::searchAll(cat, "магии");
    EXPECT_EQ(circles.skills.size(), 3u);
    EXPECT_EQ(circles.total(), 3u);

    EXPECT_EQ(game::searchAll(cat, "Ничего такого").total(), 0u);
}

// --- TrainingService -----------------------------------------------------------

TEST(TrainingServiceTest, UnknownSkill) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;  // тестовый режим: без соединения
    game::TrainingService svc(dao, cat);

    const model::CharacterSheet sheet = makeSheet();
    const game::TrainingCheck check = svc.checkSkill(sheet, 999);
    EXPECT_EQ(check.status, TrainingStatus::Unknown);
    EXPECT_FALSE(check.allowed());
    EXPECT_FALSE(check.cost.has_value());
}

TEST(TrainingServiceTest, AlreadyKnown) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    sheet.skillIds = {101};
    EXPECT_EQ(svc.checkSkill(sheet, 101).status,
              TrainingStatus::AlreadyKnown);
}

TEST(TrainingServiceTest, MissingPrerequisiteListsRequiredSkills) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    const game::TrainingCheck check = svc.checkSkill(sheet, 102);
    EXPECT_EQ(check.status, TrainingStatus::MissingPrerequisite);
    EXPECT_TRUE(contains(check.missingSkillIds, 101));

    // Предпосылка выучена — дальше проверка проходит (цена ниже).
    sheet.skillIds = {101};
    EXPECT_TRUE(svc.checkSkill(sheet, 102).allowed());
}

TEST(TrainingServiceTest, NativeTalentCostsPointsPriceInPp) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    const model::CharacterSheet sheet = makeSheet();
    const game::TrainingCheck check = svc.checkSkill(sheet, 101);
    EXPECT_EQ(check.status, TrainingStatus::Ok);
    // Талант не стоит очков прокачки, цена — basic(cat 1, step 0) = 10 рр.
    EXPECT_EQ(check.pointCost.value_or(-1), 0);
    EXPECT_EQ(check.cost.value_or(-1), 10);
    EXPECT_EQ(check.currency, Currency::Pp);
    EXPECT_EQ(check.effectiveCategory.value_or(-1), 1);
}

TEST(TrainingServiceTest, NotEnoughMoney) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    sheet.character.moneyPp = 5;  // цена 10
    EXPECT_EQ(svc.checkSkill(sheet, 101).status,
              TrainingStatus::NotEnoughMoney);
}

TEST(TrainingServiceTest, BasicSkillCostsOnePointWithinPool) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    sheet.skillIds = {101};
    sheet.branchPoints = {{1, 9}};  // 9 + 1 = 10 <= пула Воина (10)
    const game::TrainingCheck check = svc.checkSkill(sheet, 102);
    EXPECT_EQ(check.status, TrainingStatus::Ok);
    EXPECT_EQ(check.pointCost.value_or(-1), 1);
    EXPECT_EQ(check.cost.value_or(-1), 20);  // basic(cat 1, step 1)
}

TEST(TrainingServiceTest, NotEnoughPointsInBranchPool) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    sheet.skillIds = {101};
    sheet.branchPoints = {{1, 10}};  // пул исчерпан
    EXPECT_EQ(svc.checkSkill(sheet, 102).status,
              TrainingStatus::NotEnoughPoints);
}

TEST(TrainingServiceTest, AdditionalSkillIsFree) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    const model::CharacterSheet sheet = makeSheet();
    const game::TrainingCheck check = svc.checkSkill(sheet, 105);
    EXPECT_EQ(check.status, TrainingStatus::Ok);
    EXPECT_FALSE(check.cost.has_value());
    EXPECT_EQ(check.pointCost.value_or(-1), 0);
}

TEST(TrainingServiceTest, MissingPriceRowMeansFree) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    const model::CharacterSheet sheet = makeSheet();
    // 112: basic, родная категория 2, ступень 3 — строки в training_price нет.
    const game::TrainingCheck check = svc.checkSkill(sheet, 112);
    EXPECT_EQ(check.status, TrainingStatus::Ok);
    EXPECT_FALSE(check.cost.has_value());
    // Эффективная категория всё равно заполнена для сообщения.
    EXPECT_EQ(check.effectiveCategory.value_or(-1), 2);
}

TEST(TrainingServiceTest, PseudonorSkillCostsLegendarium) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    // Сс-компоненты у вне-табличного древнего навыка нет — платится
    // только Легендариум (104 «Удар тени», вне таблицы цен).
    const game::TrainingCheck check = svc.checkSkill(sheet, 104);
    EXPECT_EQ(check.status, TrainingStatus::NotEnoughMoney);
    EXPECT_FALSE(check.cost.has_value());
    EXPECT_EQ(check.legendariumCost.value_or(-1), 3);

    sheet.character.legendariumAmount = 3;
    EXPECT_TRUE(svc.checkSkill(sheet, 104).allowed());
}

// Древний «Основной» платится сс по таблице цен Псевдонора плюс
// доплата Легендариумом; цена для родного и неродного классов одинакова
// (Pseudonor/Skills.tex: «стоимость обучения для неродного класса стала
// такой же, как и для родного»).
TEST(TrainingServiceTest, AncientSkillCostsCcPlusLegendarium) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();  // Воин: чужая (не враждебная) ветка
    // 110 «Познание Воздуха 1»: базовая категория II, ступень 1 → 375 сс + 2 L.
    game::TrainingCheck check = svc.checkSkill(sheet, 110);
    EXPECT_EQ(check.status, TrainingStatus::NotEnoughMoney);
    EXPECT_EQ(check.cost.value_or(-1), 375);
    EXPECT_EQ(check.currency, Currency::Cc);
    EXPECT_EQ(check.legendariumCost.value_or(-1), 2);

    sheet.character.moneyCc = 375;
    sheet.character.legendariumAmount = 2;
    EXPECT_TRUE(svc.checkSkill(sheet, 110).allowed());

    // Родной класс — та же цена.
    sheet.character.classId = ClassRules::kMage;
    check = svc.checkSkill(sheet, 110);
    EXPECT_EQ(check.cost.value_or(-1), 375);
}

// Во враждебной ветке категория на 2 выше: I→III (500 сс за 1-ю ступень).
TEST(TrainingServiceTest, HostileBranchAncientSkillPricedTwoCategoriesUp) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    sheet.character.classId = ClassRules::kTech;  // Технарь враждует Воину
    // 118 «Физическая сила 1»: базовая категория I, враждебность → III.
    game::TrainingCheck check = svc.checkSkill(sheet, 118);
    EXPECT_EQ(check.cost.value_or(-1), 500);
    EXPECT_EQ(check.currency, Currency::Cc);
    EXPECT_EQ(check.legendariumCost.value_or(-1), 1);

    sheet.character.moneyCc = 500;
    sheet.character.legendariumAmount = 1;
    EXPECT_TRUE(svc.checkSkill(sheet, 118).allowed());
}

// Древний «Основной» очков не тратит: даже с исчерпанным пулом ветки
// навык учится (Pseudonor/Skills.tex — «система упразднена»).
TEST(TrainingServiceTest, AncientBasicSkillDoesNotSpendPoints) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    sheet.branchPoints = {{ClassRules::kMage, 15}};  // пул Мага исчерпан
    sheet.character.moneyCc = 375;      // сс-цена Познания Воздуха 1
    sheet.character.legendariumAmount = 2;  // доплата L
    // 110 «Познание Воздуха 1»: древний, «Основной», стоит 375 сс + 2 L.
    const game::TrainingCheck check = svc.checkSkill(sheet, 110);
    EXPECT_EQ(check.status, TrainingStatus::Ok);
    EXPECT_FALSE(check.pointCost.has_value());
    EXPECT_EQ(check.cost.value_or(-1), 375);
    EXPECT_EQ(check.currency, Currency::Cc);
    EXPECT_EQ(check.legendariumCost.value_or(-1), 2);
}

TEST(TrainingServiceTest, AthanorSkillTrainedInPseudonorCostsCc) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    sheet.character.worldId = 2;  // Псевдонор: 1 сс = 2 рр, цена 10 рр = 5 сс
    sheet.character.moneyCc = 4;
    game::TrainingCheck check = svc.checkSkill(sheet, 101);
    EXPECT_EQ(check.status, TrainingStatus::NotEnoughMoney);
    EXPECT_EQ(check.cost.value_or(-1), 5);
    EXPECT_EQ(check.currency, Currency::Cc);

    sheet.character.moneyCc = 5;
    EXPECT_TRUE(svc.checkSkill(sheet, 101).allowed());
}

TEST(TrainingServiceTest, CustomRequirementsNeedGmApproval) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    const model::CharacterSheet sheet = makeSheet();
    const game::TrainingCheck check = svc.checkSkill(sheet, 113);
    EXPECT_EQ(check.status, TrainingStatus::Ok);
    EXPECT_TRUE(check.needsGmApproval());
    EXPECT_EQ(check.customRequirements.size(), 1u);
}

TEST(TrainingServiceTest, SpellRequiresCircleSkill) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    // Заклинание 201 (1 уровень, Воздух) требует «1-ый круг магии Воздуха».
    game::TrainingCheck check = svc.checkSpell(sheet, 201);
    EXPECT_EQ(check.status, TrainingStatus::MissingPrerequisite);
    EXPECT_TRUE(contains(check.missingSkillIds, 103));

    sheet.skillIds = {103};
    check = svc.checkSpell(sheet, 201);
    EXPECT_EQ(check.status, TrainingStatus::Ok);
    EXPECT_TRUE(check.allowed());
    EXPECT_FALSE(check.cost.has_value());

    sheet.spellIds = {201};
    EXPECT_EQ(svc.checkSpell(sheet, 201).status,
              TrainingStatus::AlreadyKnown);
}

TEST(TrainingServiceTest, CrossElementSpellRequiresAllCircles) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    // 202 (3 уровень, Воздух+Вода) требует круги 114 и 115.
    game::TrainingCheck check = svc.checkSpell(sheet, 202);
    EXPECT_EQ(check.status, TrainingStatus::MissingPrerequisite);
    EXPECT_TRUE(contains(check.missingSkillIds, 114));
    EXPECT_TRUE(contains(check.missingSkillIds, 115));

    sheet.skillIds = {114};
    check = svc.checkSpell(sheet, 202);
    EXPECT_EQ(check.status, TrainingStatus::MissingPrerequisite);
    EXPECT_EQ(check.missingSkillIds.size(), 1u);
    EXPECT_TRUE(contains(check.missingSkillIds, 115));

    sheet.skillIds = {114, 115};
    EXPECT_TRUE(svc.checkSpell(sheet, 202).allowed());
}

TEST(TrainingServiceTest, PseudonorSpellRequiresKnowledge) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    // 203 (мир 2, 2 уровень, Вода) требует «Познание Воды 2» (116).
    game::TrainingCheck check = svc.checkSpell(sheet, 203);
    EXPECT_EQ(check.status, TrainingStatus::MissingPrerequisite);
    EXPECT_TRUE(contains(check.missingSkillIds, 116));

    sheet.skillIds = {116};
    EXPECT_TRUE(svc.checkSpell(sheet, 203).allowed());
}

// --- EquipmentService ----------------------------------------------------------

TEST(EquipmentServiceTest, UnknownInstance) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::EquipmentService svc(dao, cat);

    const model::CharacterSheet sheet = makeSheet();
    EXPECT_EQ(svc.checkEquip(sheet, 999).status, EquipStatus::UnknownItem);
    // Экземпляр есть, но шаблона 999 в справочнике нет — не экипировка.
    EXPECT_EQ(svc.checkEquip(sheet, 7).status, EquipStatus::NotEquipment);
}

TEST(EquipmentServiceTest, NonEquipmentAndNoSlot) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::EquipmentService svc(dao, cat);

    const model::CharacterSheet sheet = makeSheet();
    // 5 → 305 «Зелье лечения»: у шаблона нет типа экипировки.
    EXPECT_EQ(svc.checkEquip(sheet, 5).status, EquipStatus::NotEquipment);
    // 6 → 306: тип есть, но «Other» не имеет одноимённого слота.
    EXPECT_EQ(svc.checkEquip(sheet, 6).status, EquipStatus::NoSlot);
}

TEST(EquipmentServiceTest, AthanorItemEquipsWithoutMastery) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::EquipmentService svc(dao, cat);

    const model::CharacterSheet sheet = makeSheet();
    // 1 → 301 (Атанор, тип Оружие → слот 2): проверка редкости не действует.
    const game::EquipResult res = svc.checkEquip(sheet, 1);
    EXPECT_EQ(res.status, EquipStatus::Ok);
    EXPECT_EQ(res.slotId, 2);
    EXPECT_FALSE(res.restricted);
}

TEST(EquipmentServiceTest, PseudonorRareNoMasteryOk) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::EquipmentService svc(dao, cat);

    const model::CharacterSheet sheet = makeSheet();
    // 4 → 304 (Псевдонор, Редкая): без навыка ранг ≤ 2 допустим.
    const game::EquipResult res = svc.checkEquip(sheet, 4);
    EXPECT_EQ(res.status, EquipStatus::Ok);
    EXPECT_EQ(res.slotId, 1);  // Шлем
    EXPECT_FALSE(res.restricted);
}

TEST(EquipmentServiceTest, EpicForbiddenWithoutMastery) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::EquipmentService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    // 2 → 302 (Эпическая): без навыка запрещена вовсе.
    game::EquipResult res = svc.checkEquip(sheet, 2);
    EXPECT_EQ(res.status, EquipStatus::ForbiddenRarity);
    ASSERT_TRUE(res.requiredMastery.has_value());
    EXPECT_EQ(*res.requiredMastery, 1);

    // Навык «Древнее мастерство 1» — можно, но «с ограничениями»;
    // оружие требует ещё и «Владение оружием 1» (обязательный навык
    // всего Псевдонорского оружия и щитов).
    sheet.skillIds = {106};
    res = svc.checkEquip(sheet, 2);
    EXPECT_EQ(res.status, EquipStatus::ForbiddenSkill);
    EXPECT_NE(std::find(res.missingSkills.begin(), res.missingSkills.end(),
                        std::string("Владение оружием 1")),
              res.missingSkills.end());

    // Древнее мастерство 1 + Владение оружием 1: надет с ограничениями.
    sheet.skillIds = {106, 119};
    res = svc.checkEquip(sheet, 2);
    EXPECT_EQ(res.status, EquipStatus::Ok);
    EXPECT_TRUE(res.restricted);
}

TEST(EquipmentServiceTest, LegendaryGateByMasteryLevel) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::EquipmentService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    // 3 → 303 (Легендарная, ранг 4): нужен мастерство 2 — даже
    // с мастерством 1 предмет запрещён.
    sheet.skillIds = {106};
    game::EquipResult res = svc.checkEquip(sheet, 3);
    EXPECT_EQ(res.status, EquipStatus::ForbiddenRarity);
    ASSERT_TRUE(res.requiredMastery.has_value());
    EXPECT_EQ(*res.requiredMastery, 2);

    // Мастерство 2: допускается «с ограничениями» (плюс Владение 2).
    sheet.skillIds = {107, 120};
    res = svc.checkEquip(sheet, 3);
    EXPECT_EQ(res.status, EquipStatus::Ok);
    EXPECT_TRUE(res.restricted);

    // Мастерство 3: полный доступ, без ограничений (Владение 2).
    sheet.skillIds = {108, 120};
    res = svc.checkEquip(sheet, 3);
    EXPECT_EQ(res.status, EquipStatus::Ok);
    EXPECT_FALSE(res.restricted);
}

TEST(EquipmentServiceTest, AncientMasteryLevelParsesName) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::EquipmentService svc(dao, cat);

    model::CharacterSheet sheet = makeSheet();
    EXPECT_EQ(svc.ancientMasteryLevel(sheet), 0);

    sheet.skillIds = {107};
    EXPECT_EQ(svc.ancientMasteryLevel(sheet), 2);

    // Берётся максимум по всем выученным навыкам серии.
    sheet.skillIds = {106, 107, 108};
    EXPECT_EQ(svc.ancientMasteryLevel(sheet), 3);

    // Некорректный суффикс («Q») и уровень выше 5 игнорируются.
    sheet.skillIds = {109};
    EXPECT_EQ(svc.ancientMasteryLevel(sheet), 0);
    sheet.skillIds = {117};
    EXPECT_EQ(svc.ancientMasteryLevel(sheet), 0);
}

TEST(EquipmentServiceTest, RogueWeaponRequiresRogueSkill) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::EquipmentService svc(dao, cat);

    // 8 → 307 «Кинжал теней» (Псевдонор, Редкая): Древнее мастерство и
    // Владение оружием не нужны, но плутовское оружие требует атанорский
    // навык Плута высшей ступени (Skills.tex:42).
    const model::CharacterSheet base = makeSheet();
    model::CharacterSheet sheet = base;
    game::EquipResult res = svc.checkEquip(sheet, 8);
    EXPECT_EQ(res.status, EquipStatus::ForbiddenSkill);
    ASSERT_EQ(res.missingSkills.size(), 1u);
    EXPECT_EQ(res.missingSkills[0], "Абсолютное плутовское оружие");

    // Навык есть — кинжал надевается (без реального equip: записи в БД
    // уйдут через DAO, тестовый режим dao этого не допускает).
    sheet.skillIds = {121};
    res = svc.checkEquip(sheet, 8);
    EXPECT_EQ(res.status, EquipStatus::Ok);
    EXPECT_FALSE(res.restricted);
}

TEST(EquipmentServiceTest, HeavyWeaponRequiresStrength) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::EquipmentService svc(dao, cat);

    // 9 → 308 «Двуручный Молот» (Редкая): маркер «Двуручный» даёт
    // требование «Физическая сила 2» («весьма тяжелые предметы»).
    model::CharacterSheet sheet = makeSheet();
    game::EquipResult res = svc.checkEquip(sheet, 9);
    EXPECT_EQ(res.status, EquipStatus::ForbiddenSkill);
    ASSERT_EQ(res.missingSkills.size(), 1u);
    EXPECT_EQ(res.missingSkills[0], "Физическая сила 2");

    // «Физическая сила 1» недостаточно, «Физическая сила 2» — достаточно.
    sheet.skillIds = {122};
    EXPECT_EQ(svc.checkEquip(sheet, 9).status, EquipStatus::Ok);
    sheet.skillIds = {118};
    res = svc.checkEquip(sheet, 9);
    EXPECT_EQ(res.status, EquipStatus::ForbiddenSkill);
    EXPECT_FALSE(res.missingSkills.empty());
}

TEST(EquipmentServiceTest, HeavyShieldRequiresStrength) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::EquipmentService svc(dao, cat);

    // 10 → 309 щит с описанием «Тяжелый, но эффективный щит»: маркер
    // описания даёт низшую ступень «Физической силы» (Skills.tex:87).
    // Щиты гейтуются и «Владением оружием»: Редкая этого не требует.
    model::CharacterSheet sheet = makeSheet();
    game::EquipResult res = svc.checkEquip(sheet, 10);
    EXPECT_EQ(res.status, EquipStatus::ForbiddenSkill);
    ASSERT_EQ(res.missingSkills.size(), 1u);
    EXPECT_EQ(res.missingSkills[0], "Физическая сила 1");
    const model::Rarity* rarity = repository::byId(
        cat.rarities, cat.rarityIdx,
        repository::byId(cat.items, cat.itemIdx, 309)->rarityId);
    EXPECT_EQ(rarity->name, "Редкая");  // лестница «Владения» не сработала

    sheet.skillIds = {118};
    EXPECT_EQ(svc.checkEquip(sheet, 10).status, EquipStatus::Ok);
}

TEST(EquipmentServiceTest, CombinedMissingSkillsListed) {
    const repository::Catalog& cat = testCatalog();
    repository::CharacterDao dao;
    game::EquipmentService svc(dao, cat);

    // 11 → 310 «Огромный Кинжал»: плутовское (по «Кинжал») и тяжёлое
    // (по «Огромный») одновременно — оба недостающих навыка в списке.
    model::CharacterSheet sheet = makeSheet();
    const game::EquipResult res = svc.checkEquip(sheet, 11);
    EXPECT_EQ(res.status, EquipStatus::ForbiddenSkill);
    EXPECT_NE(std::find(res.missingSkills.begin(), res.missingSkills.end(),
                        std::string("Абсолютное плутовское оружие")),
              res.missingSkills.end());
    EXPECT_NE(std::find(res.missingSkills.begin(), res.missingSkills.end(),
                        std::string("Физическая сила 2")),
              res.missingSkills.end());
    EXPECT_EQ(res.missingSkills.size(), 2u);  // «Владение» не нужно: Редкая

    // Полный набор навыков снимает запрет полностью.
    model::CharacterSheet full = makeSheet();
    full.skillIds = {121, 122};
    EXPECT_EQ(svc.checkEquip(full, 11).status, EquipStatus::Ok);
}

// --- Ступени навыков (SkillFamilies) -------------------------------------------
//
// Отдельный справочник: в общем фикстуры ступени не связаны требованиями, а
// семейство определяется именно структурой DAG (skill_requirement), а не
// именами. Здесь собраны все три вида лестниц плюс «ловушки» — веточный гейт
// и одноимённый дубль seed-данных.

namespace {

repository::Catalog makeLadderCatalog() {
    repository::Catalog cat;
    cat.worlds = {{1, "Атанор"}, {2, "Псевдонор"}};
    cat.classes = {{1, "Воин"}, {2, "Маг"}, {3, "Кузнец"}};
    cat.skillTypes = {{1, "Фундаментальный"},
                      {2, "Основной"},
                      {3, "Дополнительный"}};
    cat.elements = {{1, "Воздух"}, {2, "Вода"}};

    // Атанорская лестница по step: 0 Основы → 3 Абсолютный. Имена склоняются
    // («Основы кузнечного дела» против «Развитое кузнечное дело») — склейка
    // идёт по step и основе последнего слова.
    model::Skill smith0{.id = 401, .worldId = 1, .name = "Основы кузнечного дела",
                        .classId = 3, .typeId = 2, .category = 1, .step = 0};
    model::Skill smith1{.id = 402, .worldId = 1, .name = "Развитое кузнечное дело",
                        .classId = 3, .typeId = 2, .category = 1, .step = 1,
                        .requiredSkillIds = {401}};
    model::Skill smith2{.id = 403, .worldId = 1, .name = "Искусное кузнечное дело",
                        .classId = 3, .typeId = 2, .category = 1, .step = 2,
                        .requiredSkillIds = {402}};
    model::Skill smith3{.id = 404, .worldId = 1, .name = "Абсолютное кузнечное дело",
                        .classId = 3, .typeId = 2, .category = 1, .step = 3,
                        .requiredSkillIds = {403}};

    // Круги магии Атанора: порядковое числительное в начале имени.
    model::Skill air1{.id = 410, .worldId = 1, .name = "1-ый круг магии Воздуха",
                      .classId = 2, .typeId = 2, .category = 1, .step = 0};
    model::Skill air2{.id = 411, .worldId = 1, .name = "2-ой круг магии Воздуха",
                      .classId = 2, .typeId = 2, .category = 1, .step = 1,
                      .requiredSkillIds = {410}};
    model::Skill air3{.id = 412, .worldId = 1, .name = "3-ий круг магии Воздуха",
                      .classId = 2, .typeId = 2, .category = 1, .step = 2,
                      .requiredSkillIds = {411}};

    // Псевдонорская лестница без step: номер в конце имени.
    model::Skill ancient1{.id = 421, .worldId = 2, .name = "Древнее мастерство 1",
                          .typeId = 3, .legendariumCost = 1};
    model::Skill ancient2{.id = 422, .worldId = 2, .name = "Древнее мастерство 2",
                          .typeId = 3, .legendariumCost = 2,
                          .requiredSkillIds = {421}};
    model::Skill ancient3{.id = 423, .worldId = 2, .name = "Древнее мастерство 3",
                          .typeId = 3, .legendariumCost = 3,
                          .requiredSkillIds = {422}};
    // Похожее имя, но не ступень: хвост «Q» не число.
    model::Skill ancientBad{.id = 424, .worldId = 2,
                            .name = "Древнее мастерство Q", .typeId = 3};

    // Веточный гейт: требует другой навык той же ступени — не семейство.
    model::Skill sword1{.id = 430, .worldId = 1, .name = "Основы владения мечом",
                        .classId = 1, .typeId = 2, .category = 1, .step = 0};
    // Вторая ступень меча требует и предыдущую ступень меча, и «Развитое
    // воинство» — то есть смешивает лестничное ребро с веточным гейтом.
    model::Skill sword2{.id = 431, .worldId = 1, .name = "Развитое владение мечом",
                        .classId = 1, .typeId = 2, .category = 1, .step = 1,
                        .requiredSkillIds = {430, 432}};
    model::Skill warfare1{.id = 432, .worldId = 1, .name = "Развитое воинство",
                          .classId = 1, .typeId = 2, .category = 1, .step = 1};

    // Одноимённый дубль seed-данных: две «Кузнечные магии» без требований
    // друг к другу — структурно это разные одиночные навыки.
    model::Skill smithMagic1{.id = 440, .worldId = 1, .name = "Кузнечная магия",
                             .classId = 3, .typeId = 3};
    model::Skill smithMagic2{.id = 441, .worldId = 1, .name = "Кузнечная магия",
                             .classId = 3, .typeId = 3};

    cat.skills = {smith0,      smith1,      smith2,      smith3,
                  air1,        air2,        air3,        ancient1,
                  ancient2,    ancient3,    ancientBad,  sword1,
                  sword2,      warfare1,    smithMagic1, smithMagic2};

    // Цены: ступени 0..3 категории I атанорской ветки basic.
    cat.trainingPrices = {{1, 1, "basic", 1, 0, 10},
                          {2, 1, "basic", 1, 1, 20},
                          {3, 1, "basic", 1, 2, 30},
                          {4, 1, "basic", 1, 3, 40}};

    // Заклинания: уровень 1 требует «1-ый круг магии Воздуха».
    cat.spells = {{.id = 451, .worldId = 1, .name = "Удар ветра",
                   .spellTypeId = 1, .level = 1, .elementIds = {1}},
                  {.id = 452, .worldId = 1, .name = "Порыв",
                   .spellTypeId = 1, .level = 2, .elementIds = {1}}};

    cat.buildIndexes();
    return cat;
}

const repository::Catalog& ladderCatalog() {
    static const repository::Catalog cat = makeLadderCatalog();
    return cat;
}

}  // namespace

TEST(SkillFamiliesTest, StepLadderIsOneFamily) {
    const game::SkillFamilies families(ladderCatalog());

    const game::SkillFamily* family = families.familyOf(402);
    ASSERT_NE(family, nullptr);
    EXPECT_EQ(family->skillIds,
              (std::vector<int>{401, 402, 403, 404}));  // по возрастанию ступени
    EXPECT_EQ(families.sizeOf(404), 4);
    EXPECT_EQ(families.stageOf(401), 1);
    EXPECT_EQ(families.stageOf(404), 4);
}

TEST(SkillFamiliesTest, CollapseKeepsOnlyHighestStage) {
    const repository::Catalog& cat = ladderCatalog();
    const game::SkillFamilies families(cat);

    model::CharacterSheet sheet;
    sheet.skillIds = {401, 402, 403};
    EXPECT_EQ(families.collapse(sheet), (std::vector<int>{403}));
    EXPECT_EQ(families.topKnownId(sheet, 401), 403);

    // Высшая ступень удовлетворяет требование низшей и перекрывает её.
    EXPECT_TRUE(families.knowsAtLeast(sheet, 401));
    EXPECT_FALSE(families.knowsAtLeast(sheet, 404));
    int higher = 0;
    EXPECT_TRUE(families.hasHigherKnown(sheet, 401, &higher));
    EXPECT_EQ(higher, 403);
    EXPECT_FALSE(families.hasHigherKnown(sheet, 403, &higher));
}

TEST(SkillFamiliesTest, NumberedAndOrdinalLadders) {
    const repository::Catalog& cat = ladderCatalog();
    const game::SkillFamilies families(cat);

    // «Древнее мастерство 1..3» — номер в конце имени, step в данных пуст.
    EXPECT_EQ(families.sizeOf(421), 3);
    EXPECT_EQ(families.stageOf(423), 3);
    EXPECT_EQ(families.sizeOf(424), 0);  // «… Q» — не ступень

    // Круги магии — порядковое числительное в начале имени.
    EXPECT_EQ(families.sizeOf(411), 3);

    model::CharacterSheet sheet;
    sheet.skillIds = {421, 422};
    EXPECT_EQ(families.collapse(sheet), (std::vector<int>{422}));
}

TEST(SkillFamiliesTest, BranchGateAndSameNameStaySingle) {
    const repository::Catalog& cat = ladderCatalog();
    const game::SkillFamilies families(cat);

    // «Развитое владение мечом» требует «Основы владения мечом» и
    // «Развитое воинство»: первое ребро лестничное, второе — веточный гейт
    // (разные основы имён), поэтому семейство не склеивает разные линии.
    EXPECT_EQ(families.sizeOf(431), 2);
    EXPECT_EQ(families.familyOf(432), nullptr);
    EXPECT_EQ(families.sizeOf(432), 0);

    // Одноимённые «Кузнечные магии» структурно не связаны — обе одиночные,
    // и схлопывание не склеивает их по имени.
    EXPECT_EQ(families.familyOf(440), nullptr);
    EXPECT_EQ(families.familyOf(441), nullptr);
    model::CharacterSheet sheet;
    sheet.skillIds = {440, 441};
    EXPECT_EQ(families.collapse(sheet), (std::vector<int>{440, 441}));
}

TEST(TrainingServiceTest, HigherStageBlocksLowerPurchase) {
    const repository::Catalog& cat = ladderCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    model::CharacterSheet sheet;
    sheet.character.id = 1;
    sheet.character.worldId = 1;
    sheet.character.classId = 3;
    sheet.character.moneyPp = 1000;
    // Ступень 1 не изучалась, но ступень 3 у персонажа есть — покупать
    // низшую незачем.
    sheet.skillIds = {402, 403};
    const game::TrainingCheck check = svc.checkSkill(sheet, 401);
    EXPECT_EQ(check.status, TrainingStatus::Superseded);
    EXPECT_EQ(check.higherSkillId, 403);
    EXPECT_FALSE(check.allowed());

    // Следующая ступень после высшей изученной — покупается как обычно.
    EXPECT_EQ(svc.checkSkill(sheet, 404).status, TrainingStatus::Ok);
}

TEST(TrainingServiceTest, SpellRequirementMetByHigherCircle) {
    const repository::Catalog& cat = ladderCatalog();
    repository::CharacterDao dao;
    game::TrainingService svc(dao, cat);

    // Пустой лист: заклинание 1-го уровня требует «1-ый круг магии Воздуха».
    model::CharacterSheet empty;
    empty.character.id = 1;
    game::TrainingCheck check = svc.checkSpell(empty, 451);
    EXPECT_EQ(check.status, TrainingStatus::MissingPrerequisite);
    ASSERT_EQ(check.missingSkillIds.size(), 1u);
    EXPECT_EQ(check.missingSkillIds[0], 410);

    // Изучен только 3-ий круг: он подразумевает 1-ый и 2-ой — заклинания
    // первого и второго уровня доступны.
    model::CharacterSheet sheet;
    sheet.character.id = 1;
    sheet.skillIds = {412};
    EXPECT_EQ(svc.checkSpell(sheet, 451).status, TrainingStatus::Ok);
    EXPECT_EQ(svc.checkSpell(sheet, 452).status, TrainingStatus::Ok);
}
