#include "TravelService.hpp"

#include <optional>

namespace game {

TravelService::TravelService(repository::CharacterDao& dao,
                             const repository::Catalog& cat,
                             const CharacterService& chars)
    : dao_(dao), cat_(cat), chars_(chars) {}

TravelService::Status TravelService::check(
    const model::CharacterSheet& sheet, int worldId) const {
    if (!repository::byId(cat_.worlds, cat_.worldIdx, worldId))
        return Status::UnknownWorld;
    if (worldId == sheet.character.worldId) return Status::SameWorld;
    // Портал открывается только с 15 уровня: ниже — ходить некуда.
    if (sheet.character.level < kPortalLevel) return Status::LevelTooLow;
    return Status::Ok;
}

std::vector<TravelService::Destination> TravelService::destinations(
    const model::CharacterSheet& sheet) const {
    std::vector<Destination> out;
    for (const model::World& world : cat_.worlds)
        if (world.id != sheet.character.worldId)
            out.push_back({world.id, world.name});
    return out;
}

TravelService::LeftBehind TravelService::leftBehind(
    const model::CharacterSheet& sheet) const {
    LeftBehind out;
    out.items = static_cast<int>(sheet.items.size());
    out.artifacts = static_cast<int>(sheet.artifactIds.size());
    out.horses = static_cast<int>(sheet.horseIds.size());
    return out;
}

TravelService::Status TravelService::travel(model::CharacterSheet& sheet,
                                            int worldId) {
    const Status status = check(sheet, worldId);
    if (status != Status::Ok) return status;

    // Фракция принадлежит прежнему миру — при переходе сбрасывается.
    // Имущество не трогаем: у вещей, экипировки, артефактов и лошадей
    // свой world_id (V6), поэтому они просто перестают быть видны.
    dao_.setCharacterLocation(sheet.character.id, worldId, std::nullopt);
    sheet.character.worldId = worldId;
    sheet.character.fractionId.reset();
    chars_.reload(sheet);
    return Status::Ok;
}

}  // namespace game
