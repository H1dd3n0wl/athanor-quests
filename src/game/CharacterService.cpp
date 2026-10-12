#include "CharacterService.hpp"
#include "ClassRules.hpp"

#include <stdexcept>
#include <string>

namespace game {

namespace {

// Поиск справочной записи по имени. Нужен, чтобы не завязывать правила на
// числовые id классов/типов (они приходят из seed-данных).
template <typename T>
const T* byName(const std::vector<T>& items, const std::string& name) {
    for (const auto& item : items)
        if (item.name == name) return &item;
    return nullptr;
}

// Имя базовой (первой) ступени навыка в seed: «Основы …».
constexpr const char* kBaseSkillPrefix = "Основы ";

}  // namespace

CharacterService::CharacterService(repository::CharacterDao& dao,
                                   const repository::Catalog& cat)
    : dao_(dao), cat_(cat) {}

std::vector<int> CharacterService::grantPackage(int characterId,
                                                int classId) const {
    // Стартовый пакет класса: талант-основа (Фундаментальный без предпосылок)
    // и основы базовых навыков (Основной, имя начинается с «Основы »). У Мага
    // это только «1-ый магический навык» — круги выдаются отдельно, по выбору.
    const model::SkillType* fundamental =
        byName(cat_.skillTypes, "Фундаментальный");
    const model::SkillType* basic = byName(cat_.skillTypes, "Основной");

    std::vector<int> granted;
    for (const auto& skill : cat_.skills) {
        if (skill.classId != classId) continue;
        const bool talentBase = fundamental && skill.typeId == fundamental->id &&
                                skill.requiredSkillIds.empty();
        const bool skillBase = basic && skill.typeId == basic->id &&
                               skill.name.rfind(kBaseSkillPrefix, 0) == 0;
        if (!talentBase && !skillBase) continue;
        dao_.learnSkill(characterId, skill.id);
        granted.push_back(skill.id);
    }
    return granted;
}

void CharacterService::recomputeLevel(model::CharacterSheet& sheet) const {
    // Уровень — производный кэш: сумма потраченных очков по всем веткам.
    refreshLevel(sheet);
    dao_.updateCharacter(sheet.character);
}

void CharacterService::fillSheet(model::CharacterSheet& sheet) const {
    const int id = sheet.character.id;
    sheet.items = dao_.itemsOf(id);
    for (const auto& [slotId, instanceId] : dao_.equipmentOf(id))
        sheet.equipment.emplace(slotId, instanceId);
    sheet.skillIds = dao_.skillsOf(id);
    sheet.spellIds = dao_.spellsOf(id);
    sheet.artifactIds = dao_.artifactsOf(id);
    for (const auto& [slotId, artifactId] : dao_.artifactSlotsOf(id))
        sheet.artifactSlots.emplace(slotId, artifactId);
    sheet.horseIds = dao_.horsesOf(id);
    for (const auto& [classId, spent] : dao_.branchPointsOf(id))
        sheet.branchPoints.emplace(classId, spent);
    refreshCircles(sheet, cat_);
}

model::CharacterSheet
CharacterService::createCharacter(const model::Character& character) {
    if (!character.classId)
        throw std::invalid_argument(
            "CharacterService: родной класс (classId) обязателен");

    model::CharacterSheet sheet;
    sheet.character = character;
    sheet.character.id = dao_.createCharacter(character);

    // Стартовый пакет и первое очко в родной ветке.
    sheet.skillIds = grantPackage(sheet.character.id, *character.classId);
    sheet.branchPoints[*character.classId] = 1;
    dao_.addBranchPoints(sheet.character.id, *character.classId, 1);

    recomputeLevel(sheet);    // уровень = сумма очков (1)
    refreshCircles(sheet, cat_);  // круги/мана + флаг выбора начального круга
    return sheet;
}

bool CharacterService::grantSkillGm(model::CharacterSheet& sheet,
                                    int skillId) {
    const model::Skill* skill =
        repository::byId(cat_.skills, cat_.skillIdx, skillId);
    if (!skill || sheet.hasSkill(skillId)) return false;

    dao_.learnSkill(sheet.character.id, skillId);
    sheet.skillIds.push_back(skillId);
    // Очков не тратит; пересчитывает круги/ману и снимает флаг выбора круга.
    refreshCircles(sheet, cat_);
    return true;
}

CharacterService::WalletStatus
CharacterService::adjustMoney(model::CharacterSheet& sheet, Wallet wallet,
                              int delta) {
    if (delta == 0) return WalletStatus::Ok;
    int* balance = nullptr;
    switch (wallet) {
        case Wallet::Pp: balance = &sheet.character.moneyPp; break;
        case Wallet::Cc: balance = &sheet.character.moneyCc; break;
        case Wallet::L:
            balance = &sheet.character.legendariumAmount;
            break;
    }
    if (*balance + delta < 0) return WalletStatus::WouldGoNegative;
    *balance += delta;
    dao_.updateCharacter(sheet.character);
    return WalletStatus::Ok;
}

int CharacterService::giveItem(model::CharacterSheet& sheet,
                               int templateId) {
    // Правил приобретения в игре нет — проверяется только существование
    // шаблона («выдать несуществующее» — ошибка данных, а не игры).
    const model::ItemTemplate* item =
        repository::byId(cat_.items, cat_.itemIdx, templateId);
    if (!item) return 0;
    const int instanceId =
        dao_.addItemInstance(sheet.character.id, templateId);
    model::ItemInstance instance;
    instance.id = instanceId;
    instance.templateId = templateId;
    instance.ownerId = sheet.character.id;
    sheet.items.push_back(instance);
    return instanceId;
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
