#include "TravelService.hpp"

#include <optional>

namespace game {

TravelService::TravelService(repository::CharacterDao& dao,
                             const repository::Catalog& cat,
                             const CharacterService& chars)
    : dao_(dao), cat_(cat), chars_(chars) {}

TravelService::Status TravelService::checkPortal(
    const model::CharacterSheet& sheet, int worldId) const {
    if (!repository::byId(cat_.worlds, cat_.worldIdx, worldId))
        return Status::UnknownWorld;
    // Портал открывается только с 15 уровня — и только для чужого мира:
    // внутри своего мира персонаж просто меняет страну (фракцию).
    if (worldId != sheet.character.worldId &&
        sheet.character.level < kPortalLevel)
        return Status::LevelTooLow;
    return Status::Ok;
}

TravelService::Status TravelService::check(
    const model::CharacterSheet& sheet, int worldId, int fractionId) const {
    const Status portal = checkPortal(sheet, worldId);
    if (portal != Status::Ok) return portal;

    // Фракция обязана принадлежать миру назначения: бот ищет только по
    // фракциям выбранного измерения, так что расхождение — недоверенный
    // ввод callback-данных, а не ветка сценария.
    const model::Fraction* fraction =
        repository::byId(cat_.fractions, cat_.fractionIdx, fractionId);
    if (!fraction || fraction->worldId != worldId)
        return Status::FractionMismatch;
    // Повторный выбор своей фракции — не переход.
    if (sheet.character.fractionId &&
        *sheet.character.fractionId == fractionId)
        return Status::SameFraction;
    return Status::Ok;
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
                                            int worldId, int fractionId) {
    const Status status = check(sheet, worldId, fractionId);
    if (status != Status::Ok) return status;

    // Свой мир — смена страны, чужой — портал: в обоих случаях пишется
    // пара (мир, фракция) одной записью. Имущество не трогаем: у вещей,
    // экипировки, артефактов и лошадей свой world_id (V6), поэтому при
    // смене измерения оно просто перестаёт быть видным, а внутри мира
    // остаётся с персонажем.
    dao_.setCharacterLocation(sheet.character.id, worldId, fractionId);
    sheet.character.worldId = worldId;
    sheet.character.fractionId = fractionId;
    chars_.reload(sheet);
    return Status::Ok;
}

}  // namespace game
