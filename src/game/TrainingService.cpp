#include "TrainingService.hpp"

namespace game {

TrainingService::TrainingService(repository::CharacterDao& dao,
                                 const repository::Catalog& cat)
    : dao_(dao), cat_(cat) {}

int TrainingService::athanorWorldId() const {
    for (const auto& world : cat_.worlds)
        if (world.name == "Атанор") return world.id;
    return 1;  // запасной вариант: Атанор — первый мир
}

int TrainingService::balanceFor(const model::CharacterSheet& sheet,
                                int worldId) const {
    return worldId == athanorWorldId() ? sheet.character.moneyPp
                                       : sheet.character.legendariumAmount;
}

int& TrainingService::balanceFor(model::CharacterSheet& sheet, int worldId) {
    return worldId == athanorWorldId() ? sheet.character.moneyPp
                                       : sheet.character.legendariumAmount;
}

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

    if (skill->cost && balanceFor(sheet, skill->worldId) < *skill->cost) {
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
        const model::Skill* skill =
            repository::byId(cat_.skills, cat_.skillIdx, skillId);
        if (!skill) return check;
        balanceFor(sheet, skill->worldId) -= *check.cost;
        dao_.updateCharacter(sheet.character);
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
