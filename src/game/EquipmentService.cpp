#include "EquipmentService.hpp"

#include <algorithm>
#include <cctype>
#include <string>

namespace game {

namespace {

// Канонический порядок редкостей (энциклопедия, Pseudonor/Market.tex):
// Мифическая реже Легендарной, но не Единственная, поэтому в ранге
// Мифическая = 5, Единственная = 6. id в rarity.csv этому порядку не
// соответствуют (Е=5, М=6), поэтому ранг считается по имени.
int rarityRank(const std::string& name) {
    if (name == "Обычная") return 1;
    if (name == "Редкая") return 2;
    if (name == "Эпическая") return 3;
    if (name == "Легендарная") return 4;
    if (name == "Мифическая") return 5;
    if (name == "Единственная") return 6;
    return 99;  // неизвестная редкость — максимально строгая
}

// Ранг редкости, доступной «без ограничений» по уровню Древнего мастерства:
// без навыка и на 1 уровне — Редкая (Эпическая уже требует навыка),
// дальше +1 за уровень: 2 → Эпическая, 3 → Легендарная, 4 → Мифическая,
// 5 → Единственная.
int fullAccessRank(int mastery) {
    if (mastery <= 0) return 2;
    return std::min(mastery + 1, 6);
}

// Допускает ли уровень навыка редкость заданного ранга: полностью или
// «с ограничениями» (следующий ранг после полного доступа). Ограничения
// начинаются с 1 уровня — без навыка экипировать Псевдонорские вещи
// Эпической редкости и выше нельзя вовсе.
bool masteryAllows(int mastery, int rank) {
    const int full = fullAccessRank(mastery);
    return rank <= full || (mastery >= 1 && rank <= full + 1);
}

// Минимальный уровень навыка, допускающий редкость (для сообщения бота).
std::optional<int> requiredMasteryFor(int rank) {
    for (int mastery = 0; mastery <= 5; ++mastery)
        if (masteryAllows(mastery, rank)) return mastery;
    return std::nullopt;  // ранг недостижим (неизвестная редкость)
}

constexpr const char* kAncientMasteryPrefix = "Древнее мастерство ";

}  // namespace

EquipmentService::EquipmentService(repository::CharacterDao& dao,
                                   const repository::Catalog& cat)
    : dao_(dao), cat_(cat) {}

int EquipmentService::pseudonorWorldId() const {
    for (const auto& world : cat_.worlds)
        if (world.name == "Псевдонор") return world.id;
    return 2;  // запасной вариант: Псевдонор — второй мир
}

int EquipmentService::ancientMasteryLevel(
    const model::CharacterSheet& sheet) const {
    // Максимальный номер выученного навыка «Древнее мастерство N» (1..5).
    const auto isDigit = [](unsigned char c) { return std::isdigit(c) != 0; };
    int level = 0;
    for (const auto& skill : cat_.skills) {
        if (skill.name.rfind(kAncientMasteryPrefix, 0) != 0) continue;
        const std::string suffix =
            skill.name.substr(std::string(kAncientMasteryPrefix).size());
        if (suffix.empty() ||
            !std::all_of(suffix.begin(), suffix.end(), isDigit))
            continue;
        const int n = std::stoi(suffix);
        if (n > level && n <= 5 && sheet.hasSkill(skill.id)) level = n;
    }
    return level;
}

EquipResult EquipmentService::checkEquip(const model::CharacterSheet& sheet,
                                         int itemInstanceId) const {
    EquipResult res;

    const model::ItemInstance* instance = sheet.findItem(itemInstanceId);
    if (!instance) {
        res.status = EquipStatus::UnknownItem;
        return res;
    }

    const model::ItemTemplate* item =
        repository::byId(cat_.items, cat_.itemIdx, instance->templateId);
    if (!item || !item->equipmentTypeId) {
        res.status = EquipStatus::NotEquipment;
        return res;
    }

    const model::EquipmentType* type = repository::byId(
        cat_.equipmentTypes, cat_.equipmentTypeIdx, *item->equipmentTypeId);
    if (!type) {
        res.status = EquipStatus::NotEquipment;
        return res;
    }

    // Слот по имени типа: equipment_slot хранит одноимённые слоты,
    // у типа Other слота нет — такой предмет надеть нельзя.
    const model::EquipmentSlot* slot = nullptr;
    for (const auto& candidate : cat_.equipmentSlots)
        if (candidate.name == type->name) {
            slot = &candidate;
            break;
        }
    if (!slot) {
        res.status = EquipStatus::NoSlot;
        return res;
    }
    res.slotId = slot->id;

    // Гейтинг редкости действует только на Псевдонорские предметы:
    // в Атаноре можно пользоваться любым предметом без классовых навыков.
    if (item->worldId != pseudonorWorldId()) {
        res.status = EquipStatus::Ok;
        return res;
    }

    const model::Rarity* rarity =
        repository::byId(cat_.rarities, cat_.rarityIdx, item->rarityId);
    const int rank = rarity ? rarityRank(rarity->name) : 99;
    const int mastery = ancientMasteryLevel(sheet);

    if (!masteryAllows(mastery, rank)) {
        res.status = EquipStatus::ForbiddenRarity;
        res.requiredMastery = requiredMasteryFor(rank);
        return res;
    }

    res.status = EquipStatus::Ok;
    // Редкость следующего ранга за полным доступом — «с ограничениями».
    res.restricted = rank > fullAccessRank(mastery);
    return res;
}

EquipResult EquipmentService::equip(model::CharacterSheet& sheet,
                                    int itemInstanceId) {
    EquipResult res = checkEquip(sheet, itemInstanceId);
    if (!res.allowed()) return res;

    const auto it = sheet.equipment.find(res.slotId);
    if (it != sheet.equipment.end() && it->second != itemInstanceId)
        res.replacedInstanceId = it->second;

    dao_.equip(sheet.character.id, res.slotId, itemInstanceId);
    sheet.equipment[res.slotId] = itemInstanceId;
    return res;
}

bool EquipmentService::unequip(model::CharacterSheet& sheet,
                               int equipmentSlotId) {
    const auto it = sheet.equipment.find(equipmentSlotId);
    if (it == sheet.equipment.end()) return false;

    dao_.unequip(sheet.character.id, equipmentSlotId);
    sheet.equipment.erase(it);
    return true;
}

}  // namespace game
