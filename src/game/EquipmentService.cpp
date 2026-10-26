#include "EquipmentService.hpp"

#include <algorithm>
#include <cctype>
#include <string>

namespace game {

namespace {

// Пороги правил Древнего мастерства (см. Pseudonor/Skills.tex).
constexpr int kRankRare = 2;      // полный доступ без навыка — «Редкая»
constexpr int kRankUnique = 6;    // предельный ранг — «Единственная»
constexpr int kRankUnknown = 99;  // неизвестная редкость: запрещает всё
constexpr int kMaxMastery = 5;    // верхний уровень «Древнего мастерства»

// Канонический порядок редкостей (энциклопедия, Pseudonor/Market.tex):
// Мифическая реже Легендарной, но не Единственная, поэтому в ранге
// Мифическая = 5, Единственная = 6. id в rarity.csv этому порядку не
// соответствуют (Е=5, М=6), поэтому ранг считается по имени.
int rarityRank(const std::string& name) {
    if (name == "Обычная") return 1;
    if (name == "Редкая") return kRankRare;
    if (name == "Эпическая") return 3;
    if (name == "Легендарная") return 4;
    if (name == "Мифическая") return 5;
    if (name == "Единственная") return kRankUnique;
    // Неизвестная редкость: максимально строгий ранг, запрещает всё.
    return kRankUnknown;
}

// Ранг редкости, доступной «без ограничений» по уровню Древнего мастерства:
// без навыка и на 1 уровне — Редкая (Эпическая уже требует навыка),
// дальше +1 за уровень: 2 → Эпическая, 3 → Легендарная, 4 → Мифическая,
// 5 → Единственная.
int fullAccessRank(int mastery) {
    if (mastery <= 0) return kRankRare;  // без навыка доступен ранг ≤ Редкой
    return std::min(mastery + 1, kRankUnique);  // потолок — Единственная
}

// Допускает ли уровень навыка редкость заданного ранга: полностью или
// «с ограничениями» (следующий ранг после полного доступа). Ограничения
// начинаются с 1 уровня — без навыка экипировать Псевдонорские вещи
// Эпической редкости и выше нельзя вовсе.
bool masteryAllows(int mastery, int rank) {
    const int full = fullAccessRank(mastery);
    // Ранг за полным доступом допускается «с ограничениями» —
    // только при наличии навыка (уровень ≥ 1).
    return rank <= full || (mastery >= 1 && rank <= full + 1);
}

// Минимальный уровень навыка, допускающий редкость (для сообщения бота).
std::optional<int> requiredMasteryFor(int rank) {
    // Уровни навыка «Древнее мастерство N», N в 1..kMaxMastery.
    for (int mastery = 0; mastery <= kMaxMastery; ++mastery)
        if (masteryAllows(mastery, rank)) return mastery;
    return std::nullopt;  // ранг недостижим (неизвестная редкость)
}

// Уровень «Древнее мастерство N» хранится в имени навыка: суффикс после
// префикса — число 1..kMaxMastery (см. ancientMasteryLevel).
constexpr const char* kAncientMasteryPrefix = "Древнее мастерство ";

// «Владение оружием N» и «Физическая сила N» — обязательные навыки
// предметов Псевдонора; уровень хранится в имени навыка (суффикс N).
constexpr const char* kWeaponMasteryPrefix = "Владение оружием ";
constexpr const char* kPhysicalStrengthPrefix = "Физическая сила ";
// Атанорский навык Плута, требуемый плутовским оружием Псевдонора
// (Skills.tex:42).
constexpr const char* kRogueWeaponSkill = "Абсолютное плутовское оружие";

// Плутовское оружие: определение строго по названию предмета.
// Кинжал — плутовский архетип в самом названии; у остальных плутовским
// считается профиль описания (яды, зельеварение, уличное оружие
// скрытного боя), который перевешивает «магический» архетип названия
// («Ядовитый Посох», «Посох Крови»).
bool isRogueWeapon(const std::string& name) {
    if (name.find("Кинжал") != std::string::npos) return true;
    static const std::string kRogueExact[] = {
        "Ядовитый Посох",                      // яды — сфера Плута
        "Посох Крови",                         // зельеварение — сфера Плута
        "Кастет Пустоши",                      // уличное оружие скрытного боя
        "Хлыст Могучего Океана",               // хлыст — плутовский профиль
    };
    for (const auto& exact : kRogueExact)
        if (name == exact) return true;
    return false;
}

// Тяжёлое вооружение и его ступень «Физической силы» (Skills.tex:87–91):
// 3 — «оружие любой тяжести» (описание «невероятно сложен в
// использовании»), 2 — маркеры «Огромный/Двуручный/Молот/Дубина»
// («весьма тяжелые предметы»), 1 — щит с описанием «Тяжелый...»
// («тяжелые щиты и мечи»). Определение только по названию/описанию.
std::optional<int> requiredPhysicalStrength(const std::string& name) {
    if (name == "Меч (выкованный из металла Ядра Планеты)") return 3;
    static const std::string kHeavyMarkers[] = {
        "Огромный", "Двуручный", "Молот", "Дубина",
    };
    for (const auto& marker : kHeavyMarkers)
        if (name.find(marker) != std::string::npos) return 2;
    if (name == "Щит (из метеоритного железа)") return 1;  // «Тяжелый, но эффективный щит»
    return std::nullopt;
}

// Выучен ли точный навык с данным именем.
bool knowsSkill(const repository::Catalog& cat,
                const model::CharacterSheet& sheet, const std::string& name) {
    for (const auto& skill : cat.skills)
        if (skill.name == name) return sheet.hasSkill(skill.id);
    return false;
}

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
    return skillLevelByPrefix(sheet, kAncientMasteryPrefix);
}

int EquipmentService::skillLevelByPrefix(
    const model::CharacterSheet& sheet, const std::string& prefix) const {
    // Максимальный номер выученного навыка «<prefix>N» (1..kMaxMastery).
    const auto isDigit = [](unsigned char c) { return std::isdigit(c) != 0; };
    int level = 0;
    for (const auto& skill : cat_.skills) {
        if (skill.name.rfind(prefix, 0) != 0) continue;
        const std::string suffix = skill.name.substr(prefix.size());
        if (suffix.empty() ||
            !std::all_of(suffix.begin(), suffix.end(), isDigit))
            continue;
        const int n = std::stoi(suffix);
        // Уровни ограничены 1..kMaxMastery (навык «X 6» корректен лишь как
        // ошибка данных и в вычисление не идёт).
        if (n > level && n <= kMaxMastery && sheet.hasSkill(skill.id))
            level = n;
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

    // Проверка редкости действует только для предметов мира Псевдонор;
    // предметы остальных миров надеваются без проверки навыка
    // «Древнее мастерство».
    if (item->worldId != pseudonorWorldId()) {
        res.status = EquipStatus::Ok;
        return res;
    }

    const model::Rarity* rarity =
        repository::byId(cat_.rarities, cat_.rarityIdx, item->rarityId);
    // Неизвестная редкость даёт максимально строгий ранг — запрещает всё.
    const int rank = rarity ? rarityRank(rarity->name) : kRankUnknown;
    const int mastery = ancientMasteryLevel(sheet);

    if (!masteryAllows(mastery, rank)) {
        res.status = EquipStatus::ForbiddenRarity;
        res.requiredMastery = requiredMasteryFor(rank);
        return res;
    }

    // Обязательные навыки предмета (лестница редкости уже пройдена:
    // Древнее мастерство выше не дублируется). «Оружие» и «Щит»
    // дополнительно требуют «Владение оружием N»; плутовское оружие —
    // «Абсолютное плутовское оружие»; тяжёлое — «Физическую силу N».
    std::vector<std::string> missing;

    // Плутовское оружие: абсолютное Владение Плутовским Оружием
    // (Skills.tex:42).
    if (isRogueWeapon(item->name) &&
        !knowsSkill(cat_, sheet, kRogueWeaponSkill)) {
        missing.push_back(kRogueWeaponSkill);
    }

    // Оружие и щиты: «Владение оружием N» по той же лестнице редкости,
    // что и Древнее мастерство (Skills.tex:21).
    if (type->name == "Оружие" || type->name == "Щит") {
        if (const auto need = requiredMasteryFor(rank))
            if (skillLevelByPrefix(sheet, kWeaponMasteryPrefix) < *need)
                missing.push_back(kWeaponMasteryPrefix +
                                  std::to_string(*need));
    }

    // Тяжёлое вооружение: «Физическая сила N» (Skills.tex:87–91).
    if (const auto need = requiredPhysicalStrength(item->name)) {
        if (skillLevelByPrefix(sheet, kPhysicalStrengthPrefix) < *need)
            missing.push_back(kPhysicalStrengthPrefix + std::to_string(*need));
    }

    if (!missing.empty()) {
        res.status = EquipStatus::ForbiddenSkill;
        res.missingSkills = std::move(missing);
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
