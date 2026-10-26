#include "CharacterService.hpp"
#include "ClassRules.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace game {

namespace {

// Поиск справочной записи по имени. Нужен, чтобы не завязывать правила на
// числовые id классов/типов (они приходят из справочных таблиц).
template <typename T>
const T* byName(const std::vector<T>& items, const std::string& name) {
    for (const auto& item : items)
        if (item.name == name) return &item;
    return nullptr;
}

// Имя базовой (первой) ступени навыка в справочнике: «Основы …».
constexpr const char* kBaseSkillPrefix = "Основы ";

}  // namespace

CharacterService::CharacterService(repository::CharacterDao& dao,
                                   const repository::Catalog& cat)
    : dao_(dao), cat_(cat) {}

std::vector<int> CharacterService::grantPackage(
    pqxx::transaction_base& tx, int characterId, int classId) const {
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
        dao_.learnSkill(tx, characterId, skill.id);
        granted.push_back(skill.id);
    }
    return granted;
}

void CharacterService::fillSheet(model::CharacterSheet& sheet) const {
    // Все составляющие листа читаются одним заходом: 3 запроса вместо восьми.
    const repository::SheetParts parts =
        dao_.loadSheetParts(sheet.character.id);
    sheet.items = std::move(parts.items);
    sheet.equipment.insert(parts.equipment.begin(), parts.equipment.end());
    sheet.skillIds = parts.skills;
    sheet.spellIds = parts.spells;
    sheet.artifactIds = parts.artifacts;
    sheet.artifactSlots.insert(parts.artifactSlots.begin(),
                               parts.artifactSlots.end());
    sheet.horseIds = parts.horses;
    sheet.branchPoints.insert(parts.branchPoints.begin(),
                              parts.branchPoints.end());
    refreshCircles(sheet, cat_);
}

model::CharacterSheet
CharacterService::createCharacter(const model::Character& character) {
    if (!character.classId)
        throw std::invalid_argument(
            "CharacterService: родной класс (classId) обязателен");

    model::CharacterSheet sheet;
    sheet.character = character;
    // Создание персонажа — одна транзакция «всё или ничего»: строка
    // персонажа, стартовый пакет, очко ветки и кэш уровня пишутся вместе.
    pqxx::work tx(dao_.connection());
    sheet.character.id = dao_.createCharacter(tx, character);
    sheet.skillIds = grantPackage(tx, sheet.character.id, *character.classId);
    sheet.branchPoints[*character.classId] = 1;
    dao_.addBranchPoints(tx, sheet.character.id, *character.classId, 1);
    refreshLevel(sheet);        // уровень = сумма очков (1)
    dao_.updateCharacter(tx, sheet.character);
    tx.commit();

    refreshCircles(sheet, cat_);  // круги/мана + флаг выбора начального круга
    return sheet;
}

bool CharacterService::grantSkillGm(model::CharacterSheet& sheet,
                                    int skillId) {
    const model::Skill* skill =
        repository::byId(cat_.skills, cat_.skillIdx, skillId);
    if (!skill || sheet.hasSkill(skillId)) return false;

    const std::size_t circlesBefore = sheet.circleIds.size();
    dao_.learnSkill(sheet.character.id, skillId);
    sheet.skillIds.push_back(skillId);
    // Очков не тратит; пересчитывает круги/ману и снимает флаг выбора круга.
    refreshCircles(sheet, cat_);
    grantManaForNewCircles(sheet, circlesBefore);
    if (sheet.character.mana != 0) dao_.updateCharacter(sheet.character);
    return true;
}

void CharacterService::grantManaForNewCircles(
    model::CharacterSheet& sheet, std::size_t circlesBefore) const {
    // Правило энциклопедии: максимум маны = 10 × число кругов; новый круг
    // мгновенно даёт свои 10 маны (не сверх нового максимума), старый
    // запас остаётся.
    const int circlesNow = static_cast<int>(sheet.circleIds.size());
    const int delta = circlesNow - static_cast<int>(circlesBefore);
    if (delta > 0)
        sheet.character.mana =
            std::min(sheet.maxMana(), sheet.character.mana + 10 * delta);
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

int CharacterService::deathCost(int level) {
    // common.tex («Экономика АМ»): «у вас отнимут количество рр, равное
    // уровню вашего персонажа, умноженному на 5».
    return 5 * level;
}

CharacterService::Wallet
CharacterService::worldWallet(const model::CharacterSheet& sheet) const {
    // Атанор платит рр; прочие миры (Псевдонор и будущие) — сс.
    const model::World* athanor = byName(cat_.worlds, "Атанор");
    return athanor && sheet.character.worldId == athanor->id
               ? Wallet::Pp
               : Wallet::Cc;
}

CharacterService::DeathResult
CharacterService::resurrect(model::CharacterSheet& sheet) {
    DeathResult res;
    res.currency = worldWallet(sheet);
    int* balance = res.currency == Wallet::Pp ? &sheet.character.moneyPp
                                              : &sheet.character.moneyCc;
    res.cost = deathCost(sheet.character.level);
    if (res.currency == Wallet::Cc) {
        // 1 сс = 2 рр, округление вверх — как при конверсии цен обучения.
        res.cost = (res.cost + 1) / 2;
    }
    // Списание в минус разрешено: «…ваши средства уходят в минус и
    // вступает в силу правило "До первого долга"» — учёт долга остаётся
    // за гейммастером.
    *balance -= res.cost;
    res.wentNegative = *balance < 0;
    dao_.updateCharacter(sheet.character);
    return res;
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

bool CharacterService::removeCharacter(int playerId, int characterId) {
    // Проверка владельца: чужой персонаж недоступен для удаления.
    const std::optional<model::Character> chr = dao_.getCharacter(characterId);
    if (!chr || chr->playerId != playerId) return false;
    dao_.removeCharacter(characterId);
    return true;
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
