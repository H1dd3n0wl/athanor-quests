#include "instances/CharacterSheet.hpp"

#include <algorithm>

namespace model {

namespace {

template <typename T>
bool contains(const std::vector<T>& vec, const T& value) {
    return std::find(vec.begin(), vec.end(), value) != vec.end();
}

}  // namespace

bool CharacterSheet::hasSkill(int skillId) const {
    return contains(skillIds, skillId);
}

bool CharacterSheet::hasSpell(int spellId) const {
    return contains(spellIds, spellId);
}

bool CharacterSheet::hasArtifact(int artifactId) const {
    return contains(artifactIds, artifactId);
}

bool CharacterSheet::hasHorse(int horseId) const {
    return contains(horseIds, horseId);
}

const ElsewhereWorld* CharacterSheet::elsewhereFor(int worldId) const {
    for (const auto& entry : elsewhere)
        if (entry.worldId == worldId) return &entry;
    return nullptr;
}

bool CharacterSheet::ownsArtifactAnywhere(int artifactId) const {
    if (hasArtifact(artifactId)) return true;
    for (const auto& entry : elsewhere)
        if (contains(entry.artifactIds, artifactId)) return true;
    return false;
}

const ItemInstance* CharacterSheet::findItem(int itemInstanceId) const {
    for (const auto& item : items)
        if (item.id == itemInstanceId) return &item;
    return nullptr;
}

const ItemInstance* CharacterSheet::itemInSlot(int equipmentSlotId) const {
    const auto it = equipment.find(equipmentSlotId);
    if (it == equipment.end()) return nullptr;
    return findItem(it->second);
}

bool CharacterSheet::isEquipped(int itemInstanceId) const {
    for (const auto& [slotId, instanceId] : equipment)
        if (instanceId == itemInstanceId) return true;
    return false;
}

int CharacterSheet::maxMana() const {
    // Правило энциклопедии: максимум маны = 10 x число изученных кругов.
    return 10 * static_cast<int>(circleIds.size());
}

int CharacterSheet::spentPoints() const {
    int total = 0;
    for (const auto& [classId, spent] : branchPoints) total += spent;
    return total;
}

}  // namespace model
