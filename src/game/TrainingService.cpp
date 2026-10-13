#include "TrainingService.hpp"
#include "ClassRules.hpp"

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
    : dao_(dao), cat_(cat) {}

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
        // Не-атанорский навык: цена платится Легендариумом (L) из поля
        // legendariumCost; если поля нет — цена не задана (навык бесплатен).
        if (skill.legendariumCost) {
            check.cost = skill.legendariumCost;
            check.currency = Currency::Legendarium;
        }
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

    // Навыки-предпосылки (DAG skill_requirement) должны быть выучены все.
    for (const int requiredId : skill->requiredSkillIds)
        if (!sheet.hasSkill(requiredId))
            check.missingSkillIds.push_back(requiredId);
    if (!check.missingSkillIds.empty()) {
        check.status = TrainingStatus::MissingPrerequisite;
        return check;
    }

    // Очки прокачки: только «Основной» (1 очко за ступень); пул — по ветке.
    const int basic = basicTypeId();
    check.pointCost = ClassRules::pointCost(skill->typeId, basic);
    if (*check.pointCost > 0 && skill->classId) {
        const int pool = ClassRules::pointPool(*skill->classId);
        if (branchSpent(sheet, *skill->classId) + *check.pointCost > pool) {
            check.status = TrainingStatus::NotEnoughPoints;
            return check;
        }
    }

    // Проверка баланса кошелька, которым оплачивается обучение.
    fillPrice(sheet, *skill, check);
    if (check.cost && *check.cost > 0 &&
        balanceFor(sheet, check.currency) < *check.cost) {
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
    // если менялись деньги или очки прокачки (уровень — производный кэш).
    // Списания и сам навык пишутся одной транзакцией: при сбое обучения
    // не остаётся частично потраченными деньгами или очками.
    bool dirty = false;
    pqxx::work tx(dao_.connection());
    if (check.cost && *check.cost > 0) {
        subBalance(sheet, check.currency, *check.cost);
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

    dao_.learnSkill(tx, sheet.character.id, skillId);
    tx.commit();
    sheet.skillIds.push_back(skillId);
    refreshCircles(sheet, cat_);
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
        if (required && !sheet.hasSkill(required->id))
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
