#include "TrainingService.hpp"
#include "ClassRules.hpp"

#include <algorithm>
#include <string>

namespace game {

namespace {

// Поиск справочной записи по имени.
template <typename T>
const T* byName(const std::vector<T>& items, const std::string& name) {
    for (const auto& item : items)
        if (item.name == name) return &item;
    return nullptr;
}

// Округление вверх при переводе рр -> сс (1 сс = 2 рр).
int ceilDiv(int value, int divisor) {
    return (value + divisor - 1) / divisor;
}

}  // namespace

TrainingService::TrainingService(repository::CharacterDao& dao,
                                 const repository::Catalog& cat)
    : dao_(dao), cat_(cat), families_(cat) {}

int TrainingService::athanorWorldId() const {
    for (const auto& world : cat_.worlds)
        if (world.name == "Атанор") return world.id;
    return 1;  // запасной вариант: Атанор — первый мир
}

int TrainingService::mageClassId() const {
    const model::CharacterClass* mage = byName(cat_.classes, "Маг");
    return mage ? mage->id : 0;
}

int TrainingService::basicTypeId() const {
    const model::SkillType* basic = byName(cat_.skillTypes, "Основной");
    return basic ? basic->id : 0;
}

int TrainingService::fundamentalTypeId() const {
    const model::SkillType* f = byName(cat_.skillTypes, "Фундаментальный");
    return f ? f->id : 0;
}

int TrainingService::branchSpent(const model::CharacterSheet& sheet,
                                 int classId) const {
    const auto it = sheet.branchPoints.find(classId);
    return it == sheet.branchPoints.end() ? 0 : it->second;
}

int TrainingService::balanceFor(const model::CharacterSheet& sheet,
                                Currency currency) const {
    switch (currency) {
        case Currency::Pp: return sheet.character.moneyPp;
        case Currency::Cc: return sheet.character.moneyCc;
        case Currency::Legendarium: return sheet.character.legendariumAmount;
        case Currency::None: break;
    }
    return 0;
}

void TrainingService::subBalance(model::CharacterSheet& sheet,
                                 Currency currency, int amount) {
    switch (currency) {
        case Currency::Pp: sheet.character.moneyPp -= amount; return;
        case Currency::Cc: sheet.character.moneyCc -= amount; return;
        case Currency::Legendarium:
            sheet.character.legendariumAmount -= amount;
            return;
        case Currency::None: return;
    }
}

const model::TrainingPrice* TrainingService::findPrice(
    int worldId, const std::string& group, int category, int step) const {
    for (const auto& price : cat_.trainingPrices)
        if (price.worldId == worldId && price.skillGroup == group &&
            price.category == category && price.step == step)
            return &price;
    return nullptr;
}

void TrainingService::fillPrice(const model::CharacterSheet& sheet,
                                const model::Skill& skill,
                                TrainingCheck& check) const {
    const int athanor = athanorWorldId();
    if (skill.worldId != athanor) {
        // Древний навык (Псевдонор): цена слагается из оплаты обучения
        // в сс по таблице цен Псевдонора и доплаты Легендариумом
        // (legendariumCost). Категория сложности берётся из правил
        // (Pseudonor/Skills.tex): цена для неродного класса такая же,
        // как для родного, а во враждебной ветке категория на 2 выше
        // (I→III, II→IV). «Древнее мастерство»/«Древняя подготовка»
        // в таблице цен не перечислены — платится только Легендариум.
        if (skill.legendariumCost)
            check.legendariumCost = skill.legendariumCost;

        const std::optional<int> baseCategory =
            ClassRules::ancientBaseCategory(skill.name);
        const std::optional<int> step = ClassRules::ancientStep(skill.name);
        if (!baseCategory || !step) return;

        const ClassRelation relation =
            ClassRules::relation(sheet.character.classId.value_or(0),
                                 skill.classId.value_or(0));
        const int category =
            *baseCategory + (relation == ClassRelation::Hostile ? 2 : 0);
        // Группа цен «basic»: в Псевдоноре цены едины для любой ветки.
        const model::TrainingPrice* price =
            findPrice(skill.worldId, "basic", category, *step);
        if (!price) return;  // строки цены нет — сс-компонента не задана
        check.cost = price->price;
        check.currency = Currency::Cc;
        return;
    }

    // Дополнительные навыки (без категории/ступени) бесплатны.
    if (!skill.category || !skill.step) return;

    // Группа цены в training_price: skill_group = "mage" для навыков
    // класса Мага, иначе "basic" (значения колонки см. V4__skill_training.sql);
    // навык без classId попадает в группу "basic".
    const std::string group =
        skill.classId && *skill.classId == mageClassId() ? "mage" : "basic";
    const ClassRelation relation =
        ClassRules::relation(sheet.character.classId.value_or(0),
                             skill.classId.value_or(0));
    const int category =
        *skill.category +
        ClassRules::categoryShift(skill, relation, fundamentalTypeId());
    check.effectiveCategory = category;

    const model::TrainingPrice* price =
        findPrice(athanor, group, category, *skill.step);
    // В training_price нет строки для (мир, группа, категория, ступень):
    // стоимость не регламентируется — обучение проходит бесплатно,
    // effectiveCategory остаётся заполненной для сообщения.
    if (!price) return;

    if (sheet.character.worldId == athanor) {
        check.cost = price->price;
        check.currency = Currency::Pp;
    } else {
        // Обучение атанорскому навыку в Псевдоноре — в сс (1 сс = 2 рр).
        check.cost = ceilDiv(price->price, 2);
        check.currency = Currency::Cc;
    }
}

TrainingCheck TrainingService::checkSkill(const model::CharacterSheet& sheet,
                                          int skillId) const {
    TrainingCheck check;
    const model::Skill* skill =
        repository::byId(cat_.skills, cat_.skillIdx, skillId);
    if (!skill) return check;

    check.customRequirements = skill->customRequirements;

    if (sheet.hasSkill(skillId)) {
        check.status = TrainingStatus::AlreadyKnown;
        return check;
    }

    // Ступени схлопываются: высшая освоенная ступень семейства подразумевает
    // все низшие, поэтому покупать их отдельно бессмысленно (и дорого).
    if (families_.hasHigherKnown(sheet, skillId, &check.higherSkillId)) {
        check.status = TrainingStatus::Superseded;
        return check;
    }

    // Навыки-предпосылки (DAG skill_requirement) должны быть выучены все.
    // Требование низшей ступени удовлетворяет и высшая ступень того же
    // семейства (см. SkillFamilies).
    for (const int requiredId : skill->requiredSkillIds)
        if (!families_.knowsAtLeast(sheet, requiredId))
            check.missingSkillIds.push_back(requiredId);
    if (!check.missingSkillIds.empty()) {
        check.status = TrainingStatus::MissingPrerequisite;
        return check;
    }

    // Очки прокачки: только атанорский «Основной» (1 очко за ступень),
    // пул по ветке. В Псевдоноре система очков упразднена
    // (Pseudonor/Skills.tex): древние навыки учатся при выполнении
    // требований и не тратят очки — независимо от мира персонажа.
    const int basic = basicTypeId();
    if (skill->worldId == athanorWorldId()) {
        check.pointCost = ClassRules::pointCost(skill->typeId, basic);
        if (*check.pointCost > 0 && skill->classId) {
            const int pool = ClassRules::pointPool(*skill->classId);
            if (branchSpent(sheet, *skill->classId) + *check.pointCost > pool) {
                check.status = TrainingStatus::NotEnoughPoints;
                return check;
            }
        }
    } else {
        check.pointCost = std::nullopt;
    }

    // Проверка баланса кошельков, которыми оплачивается обучение: сс
    // (или рр у атанорских навыков) и, для древних, доплата Легендариумом.
    fillPrice(sheet, *skill, check);
    if (check.cost && *check.cost > 0 &&
        balanceFor(sheet, check.currency) < *check.cost) {
        check.status = TrainingStatus::NotEnoughMoney;
        return check;
    }
    if (check.legendariumCost && *check.legendariumCost > 0 &&
        balanceFor(sheet, Currency::Legendarium) <
            *check.legendariumCost) {
        check.status = TrainingStatus::NotEnoughMoney;
        return check;
    }

    check.status = TrainingStatus::Ok;
    return check;
}

TrainingCheck TrainingService::trainSkill(model::CharacterSheet& sheet,
                                          int skillId) {
    const TrainingCheck check = checkSkill(sheet, skillId);
    if (!check.allowed()) return check;

    const model::Skill* skill =
        repository::byId(cat_.skills, cat_.skillIdx, skillId);
    if (!skill) return check;

    // Лист обновляем всегда, а строку character в БД перезаписываем только
    // если менялись деньги, мана или очки прокачки (уровень — производный
    // кэш). Списания, мана за новые круги и сам навык пишутся одной
    // транзакцией: при сбое обучения не остаётся частично потраченных
    // денег или очков.
    bool dirty = false;
    pqxx::work tx(dao_.connection());
    if (check.cost && *check.cost > 0) {
        subBalance(sheet, check.currency, *check.cost);
        dirty = true;
    }
    // Доплата Легендариумом у древних навыков — второй платёж той же
    // транзакции.
    if (check.legendariumCost && *check.legendariumCost > 0) {
        subBalance(sheet, Currency::Legendarium, *check.legendariumCost);
        dirty = true;
    }
    if (check.pointCost && *check.pointCost > 0 && skill->classId) {
        dao_.addBranchPoints(tx, sheet.character.id, *skill->classId,
                             *check.pointCost);
        sheet.branchPoints[*skill->classId] += *check.pointCost;
        refreshLevel(sheet);
        dirty = true;
    }
    if (dirty) dao_.updateCharacter(tx, sheet.character);

    const std::size_t circlesBefore = sheet.circleIds.size();
    dao_.learnSkill(tx, sheet.character.id, skillId);
    sheet.skillIds.push_back(skillId);
    refreshCircles(sheet, cat_);
    // Новый круг магии даёт свои 10 маны («максимум = 10 × круги», старый
    // запас сохраняется, сверх нового максимума — нет).
    if (sheet.circleIds.size() > circlesBefore) {
        const int delta =
            static_cast<int>(sheet.circleIds.size() - circlesBefore);
        sheet.character.mana = std::min(
            sheet.maxMana(), sheet.character.mana + 10 * delta);
        dao_.updateCharacter(tx, sheet.character);
    }
    tx.commit();
    return check;
}

TrainingCheck TrainingService::checkSpell(const model::CharacterSheet& sheet,
                                          int spellId) const {
    TrainingCheck check;
    const model::Spell* spell =
        repository::byId(cat_.spells, cat_.spellIdx, spellId);
    if (!spell) return check;

    if (sheet.hasSpell(spellId)) {
        check.status = TrainingStatus::AlreadyKnown;
        return check;
    }

    // Кросстихийное заклинание требует все соответствующие круги/Познания.
    const bool athanor = spell->worldId == athanorWorldId();
    for (const int elementId : spell->elementIds) {
        const model::Element* element =
            repository::byId(cat_.elements, cat_.elementIdx, elementId);
        if (!element) continue;
        const std::optional<std::string> name =
            ClassRules::spellRequirementName(athanor, spell->level,
                                             element->name);
        // Стихия неизвестна справочнику или уровень вне 1..5 —
        // требование по ней не проверяется.
        if (!name) continue;
        const model::Skill* required = byName(cat_.skills, *name);
        // Круг магии и «Познание стихии N» — тоже лестницы ступеней:
        // заклинание N-го уровня открывает любая ступень не ниже N-й
        // (высшая подразумевает низшие).
        if (required && !families_.knowsAtLeast(sheet, required->id))
            check.missingSkillIds.push_back(required->id);
    }

    if (!check.missingSkillIds.empty()) {
        check.status = TrainingStatus::MissingPrerequisite;
        return check;
    }

    check.status = TrainingStatus::Ok;
    return check;
}

TrainingCheck TrainingService::learnSpell(model::CharacterSheet& sheet,
                                          int spellId) {
    const TrainingCheck check = checkSpell(sheet, spellId);
    if (!check.allowed()) return check;

    dao_.learnSpell(sheet.character.id, spellId);
    sheet.spellIds.push_back(spellId);
    return check;
}

}  // namespace game
