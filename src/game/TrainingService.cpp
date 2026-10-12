#include "TrainingService.hpp"

namespace game {

TrainingService::TrainingService(repository::CharacterDao& dao,
                                 const repository::Catalog& cat)
    : dao_(dao), cat_(cat) {}

TrainingCheck TrainingService::checkSkill(const model::CharacterSheet& sheet,
                                          int skillId) const {
    TrainingCheck check;
    const model::Skill* skill =
        repository::byId(cat_.skills, cat_.skillIdx, skillId);
    if (!skill) return check;

    check.cost = skill->cost;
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

    if (skill->cost && sheet.character.money < *skill->cost) {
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

    if (check.cost && *check.cost > 0) {
        sheet.character.money -= *check.cost;
        dao_.setCharacterStats(sheet.character.id, sheet.character.level,
                               sheet.character.exp, sheet.character.money);
    }
    dao_.learnSkill(sheet.character.id, skillId);
    sheet.skillIds.push_back(skillId);
    return check;
}

TrainingCheck TrainingService::checkSpell(const model::CharacterSheet& sheet,
                                          int spellId) const {
    TrainingCheck check;
    const model::Spell* spell =
        repository::byId(cat_.spells, cat_.spellIdx, spellId);
    if (!spell) return check;
    check.status = sheet.hasSpell(spellId) ? TrainingStatus::AlreadyKnown
                                           : TrainingStatus::Ok;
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
