#include "CharacterService.hpp"

namespace game {

CharacterService::CharacterService(repository::CharacterDao& dao) : dao_(dao) {}

void CharacterService::fillSheet(model::CharacterSheet& sheet) const {
    const int id = sheet.character.id;
    sheet.items = dao_.itemsOf(id);
    for (const auto& [slotId, instanceId] : dao_.equipmentOf(id))
        sheet.equipment.emplace(slotId, instanceId);
    sheet.skillIds = dao_.skillsOf(id);
    sheet.spellIds = dao_.spellsOf(id);
    sheet.artifactIds = dao_.artifactsOf(id);
    sheet.horseIds = dao_.horsesOf(id);
}

model::CharacterSheet
CharacterService::createCharacter(const model::Character& character) {
    model::CharacterSheet sheet;
    sheet.character = character;
    sheet.character.id = dao_.createCharacter(character);
    return sheet;  // новый персонаж пуст: связи загружать нечего
}

std::optional<model::CharacterSheet>
CharacterService::loadSheet(int characterId) const {
    const std::optional<model::Character> character =
        dao_.getCharacter(characterId);
    if (!character) return std::nullopt;
    model::CharacterSheet sheet;
    sheet.character = *character;
    fillSheet(sheet);
    return sheet;
}

std::vector<model::Character> CharacterService::charactersOf(
    int playerId) const {
    return dao_.charactersOf(playerId);
}

std::optional<model::CharacterSheet> CharacterService::selectActive(
    int playerId, int characterId) const {
    dao_.setActiveCharacter(playerId, characterId);
    return loadSheet(characterId);
}

std::optional<model::CharacterSheet> CharacterService::activeSheet(
    int64_t telegramId) const {
    const std::optional<model::Player> player = dao_.findPlayer(telegramId);
    if (!player || !player->activeCharacterId) return std::nullopt;
    return loadSheet(*player->activeCharacterId);
}

}  // namespace game
