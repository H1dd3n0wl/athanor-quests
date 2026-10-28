#include "ArtifactService.hpp"

namespace game {

ArtifactService::ArtifactService(repository::CharacterDao& dao,
                                 const repository::Catalog& cat)
    : dao_(dao), cat_(cat) {}

ArtifactStatus ArtifactService::give(model::CharacterSheet& sheet,
                                     int artifactId) {
    const model::Artifact* artifact =
        repository::byId(cat_.artifacts, cat_.artifactIdx, artifactId);
    if (!artifact) return ArtifactStatus::UnknownArtifact;
    // Артефакт принадлежит персонажу целиком, а не миру: если он остался
    // за порталом, повторная выдача — AlreadyOwned (вернуться и забрать).
    if (sheet.ownsArtifactAnywhere(artifactId))
        return ArtifactStatus::AlreadyOwned;

    dao_.addArtifact(sheet.character.id, artifactId);
    sheet.artifactIds.push_back(artifactId);
    return ArtifactStatus::Ok;
}

ArtifactStatus ArtifactService::equip(model::CharacterSheet& sheet,
                                      int artifactId) {
    const model::Artifact* artifact =
        repository::byId(cat_.artifacts, cat_.artifactIdx, artifactId);
    if (!artifact) return ArtifactStatus::UnknownArtifact;
    if (!sheet.hasArtifact(artifactId)) return ArtifactStatus::NotOwned;

    // Слот берётся у шаблона; занятость — любым другим артефактом.
    // Линейный обход вместо прямого find по слоту: так проверка отличает
    // «занят другим артефактом» от «уже надет этим» (AlreadyEquipped).
    for (const auto& [slotId, holderId] : sheet.artifactSlots) {
        if (slotId != artifact->slotId) continue;
        if (holderId == artifactId) return ArtifactStatus::AlreadyEquipped;
        return ArtifactStatus::SlotTaken;
    }

    dao_.equipArtifact(sheet.character.id, artifactId, artifact->slotId);
    sheet.artifactSlots[artifact->slotId] = artifactId;
    return ArtifactStatus::Ok;
}

ArtifactStatus ArtifactService::unequip(model::CharacterSheet& sheet,
                                        int artifactId) {
    const model::Artifact* artifact =
        repository::byId(cat_.artifacts, cat_.artifactIdx, artifactId);
    if (!artifact) return ArtifactStatus::UnknownArtifact;

    auto it = sheet.artifactSlots.find(artifact->slotId);
    if (it == sheet.artifactSlots.end() || it->second != artifactId)
        return ArtifactStatus::NotEquipped;

    dao_.unequipArtifact(sheet.character.id, artifactId);
    sheet.artifactSlots.erase(it);
    return ArtifactStatus::Ok;
}

}  // namespace game
