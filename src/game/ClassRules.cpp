#include "ClassRules.hpp"

#include <array>
#include <map>
#include <string>

namespace game {

namespace {

// Поиск справочной записи по имени (id классов/типов приходят
// из справочных таблиц).
template <typename T>
const T* byName(const std::vector<T>& items, const std::string& name) {
    for (const auto& item : items)
        if (item.name == name) return &item;
    return nullptr;
}

// Родительный падеж стихии, как в именах навыков («круг магии Воздуха»,
// «Познание Воды»): справочник хранит именительный падеж.
const std::map<std::string, std::string>& elementGenitive() {
    static const std::map<std::string, std::string> kGenitive = {
        {"Воздух", "Воздуха"}, {"Вода", "Воды"}, {"Земля", "Земли"},
        {"Огонь", "Огня"},     {"Жизнь", "Жизни"}};
    return kGenitive;
}

// Порядковое числительное для круга магии Атанора.
std::string circleOrdinal(int level) {
    static const std::array<const char*, 6> kOrdinals = {
        "", "1-ый", "2-ой", "3-ий", "4-ый", "5-ый"};
    return level >= 1 && level <= 5 ? kOrdinals[level] : std::string();
}

// Префиксы имён древних навыков базовой категории I (Pseudonor/Skills.tex,
// таблица «Цены»: колонки «Физ Сила», «Эксперт по магии», «Зелья»).
constexpr std::array<const char*, 3> kAncientCategoryOne = {
    "Физическая сила ", "Эксперт по магии ", "Мастер зельеварения "};

// Префиксы имён всех прочих веточных древних навыков — категории II.
constexpr std::array<const char*, 7> kAncientCategoryTwo = {
    "Владение оружием ", "Сопротивление магии ", "Познание ",
    "Мастер зачарований ", "Сверхсила ", "Истинная скрытность ",
    "Сопротивление плута "};

}  // namespace

ClassRelation ClassRules::relation(int nativeClassId, int skillClassId) {
    if (nativeClassId == skillClassId) return ClassRelation::Native;
    // Враждебные пары классов (Технарь<->Воин, Плут<->Маг) симметричны;
    // всё прочее, кроме совпадения, — чужая ветка.
    const bool techWarrior =
        (nativeClassId == kTech && skillClassId == kWarrior) ||
        (nativeClassId == kWarrior && skillClassId == kTech);
    const bool rogueMage = (nativeClassId == kRogue && skillClassId == kMage) ||
                           (nativeClassId == kMage && skillClassId == kRogue);
    return techWarrior || rogueMage ? ClassRelation::Hostile
                                    : ClassRelation::Foreign;
}

int ClassRules::pointPool(int skillClassId) {
    // Пул очков прокачки ветки: у Мага 15, у остальных 10.
    return skillClassId == kMage ? 15 : 10;
}

int ClassRules::pointCost(int skillTypeId, int basicTypeId) {
    return skillTypeId == basicTypeId ? 1 : 0;
}

int ClassRules::categoryShift(const model::Skill& skill, ClassRelation relation,
                              int fundamentalTypeId) {
    // У Мага (и круги, и магический навык) сдвиг не зависит от типа.
    if (skill.classId && *skill.classId == kMage) {
        switch (relation) {
            case ClassRelation::Native: return 0;
            case ClassRelation::Foreign: return 1;
            case ClassRelation::Hostile: return 2;
        }
    }
    if (skill.typeId == fundamentalTypeId) {  // талант ветки
        switch (relation) {
            case ClassRelation::Native: return 0;
            case ClassRelation::Foreign: return 2;
            case ClassRelation::Hostile: return 4;
        }
    }
    switch (relation) {  // базовый навык
        case ClassRelation::Native: return 0;
        case ClassRelation::Foreign: return 1;
        case ClassRelation::Hostile: return 3;
    }
    return 0;
}

int ClassRules::spellManaCost(int level) {
    // Мана за каст по номеру круга: 1/3/6/10/15; 0 — уровень вне 1..5.
    switch (level) {
        case 1: return 1;
        case 2: return 3;
        case 3: return 6;
        case 4: return 10;
        case 5: return 15;
        default: return 0;
    }
}

std::optional<std::string> ClassRules::spellRequirementName(
    bool athanor, int level, const std::string& elementName) {
    const auto it = elementGenitive().find(elementName);
    if (it == elementGenitive().end()) return std::nullopt;
    if (athanor) {
        const std::string ordinal = circleOrdinal(level);
        if (ordinal.empty()) return std::nullopt;
        return ordinal + " круг магии " + it->second;
    }
    return "Познание " + it->second + " " + std::to_string(level);
}

bool isCircleSkill(const model::Skill& skill,
                   const repository::Catalog& cat) {
    const model::CharacterClass* mage = byName(cat.classes, "Маг");
    const model::SkillType* basic = byName(cat.skillTypes, "Основной");
    if (!mage || !basic) return false;
    if (skill.classId != mage->id || skill.typeId != basic->id) return false;
    // Атанор: «N-ый круг магии <стихия>». Псевдонор: «Познание <стихия> N» —
    // по правилам энциклопедии это эквивалент круга (Pseudonor/Skills.tex:
    // «вместо изучения определенного круга стихии магии вы осваиваете
    // Познание стихии»).
    return skill.name.find("круг магии") != std::string::npos ||
           skill.name.find("Познание ") != std::string::npos;
}

void refreshCircles(model::CharacterSheet& sheet,
                    const repository::Catalog& cat) {
    sheet.circleIds.clear();
    for (const int skillId : sheet.skillIds) {
        const model::Skill* skill =
            repository::byId(cat.skills, cat.skillIdx, skillId);
        if (skill && isCircleSkill(*skill, cat)) sheet.circleIds.push_back(skillId);
    }
    const model::CharacterClass* mage = byName(cat.classes, "Маг");
    sheet.pendingCircleChoice =
        mage && sheet.character.classId == mage->id && sheet.circleIds.empty();
}

void refreshLevel(model::CharacterSheet& sheet) {
    sheet.character.level = sheet.spentPoints();
}

int ClassRules::perfectionLevel(const model::CharacterSheet& sheet,
                                const repository::Catalog& cat) {
    // Уровень совершенствования (Pseudonor/Skills.tex): «изначально 0 и
    // повышается на единицу за каждый изученный основной навык». Считаем
    // по древним (Псевдонорским) навыкам типа «Основной» — классовые
    // ограничения у них нет («Древнее мастерство»/«Древняя подготовка»
    // тоже в счёт); атанорские навыки не повышают. Показатель вычисляемый,
    // в БД не хранится.
    const model::World* pseudonor = byName(cat.worlds, "Псевдонор");
    const model::SkillType* basic = byName(cat.skillTypes, "Основной");
    if (!pseudonor || !basic) return 0;
    int level = 0;
    for (const int skillId : sheet.skillIds) {
        const model::Skill* skill =
            repository::byId(cat.skills, cat.skillIdx, skillId);
        if (skill && skill->worldId == pseudonor->id &&
            skill->typeId == basic->id)
            ++level;
    }
    return level;
}

std::optional<int> ClassRules::ancientBaseCategory(
    const std::string& skillName) {
    // Категория I (1) — исключения из таблицы цен; остальные веточные
    // древние навыки — II (2). Прочие имена (вне таблицы цен) — nullopt.
    for (const char* prefix : kAncientCategoryOne)
        if (skillName.rfind(prefix, 0) == 0) return 1;
    for (const char* prefix : kAncientCategoryTwo)
        if (skillName.rfind(prefix, 0) == 0) return 2;
    return std::nullopt;
}

std::optional<int> ClassRules::ancientStep(const std::string& skillName) {
    // Ступень — номер в конце имени («Познание Воды 2» → 2); «Древняя
    // подготовка» и прочие без номера — nullopt.
    const std::size_t space = skillName.rfind(' ');
    if (space == std::string::npos) return std::nullopt;
    const std::string tail = skillName.substr(space + 1);
    if (tail.empty() ||
        tail.find_first_not_of("0123456789") != std::string::npos)
        return std::nullopt;
    const int step = std::stoi(tail);
    return step >= 1 ? std::optional<int>(step) : std::nullopt;
}

}  // namespace game
