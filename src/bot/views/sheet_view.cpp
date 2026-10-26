#include "views/sheet_view.hpp"

#include "ClassRules.hpp"

#include <sstream>

namespace bot::views {

namespace {

std::string worldName(const repository::Catalog& cat, int worldId) {
    const model::World* w = repository::byId(cat.worlds, cat.worldIdx, worldId);
    return w ? w->name : "—";
}

std::string className(const repository::Catalog& cat,
                      const std::optional<int>& classId) {
    if (!classId) return "—";
    const model::CharacterClass* cls =
        repository::byId(cat.classes, cat.classIdx, *classId);
    return cls ? cls->name : "—";
}

// Имена записей каталога по списку id через запятую.
template <typename T>
std::string namesOf(const std::vector<T>& vec,
                    const std::unordered_map<int, size_t>& idx,
                    const std::vector<int>& ids) {
    std::string out;
    for (const int id : ids) {
        const T* entry = repository::byId(vec, idx, id);
        if (!out.empty()) out += ", ";
        out += entry ? entry->name : std::string("?");
    }
    return out.empty() ? "—" : out;
}

}  // namespace

std::string equipmentBlock(const repository::Catalog& cat,
                           const model::CharacterSheet& sheet) {
    if (sheet.equipment.empty()) return "Экипировка: ничего не надето.";
    std::ostringstream out;
    out << "Экипировка:";
    for (const auto& [slotId, instanceId] : sheet.equipment) {
        const model::EquipmentSlot* slot =
            repository::byId(cat.equipmentSlots, cat.equipmentSlotIdx, slotId);
        const model::ItemInstance* item = sheet.findItem(instanceId);
        out << "\n  " << (slot ? slot->name : std::string("?")) << ": ";
        if (!item) {
            out << "?";
            continue;
        }
        const model::ItemTemplate* tpl =
            repository::byId(cat.items, cat.itemIdx, item->templateId);
        out << (tpl ? tpl->name : std::string("?"));
        if (tpl) {
            const model::Rarity* rarity = repository::byId(
                cat.rarities, cat.rarityIdx, tpl->rarityId);
            out << " [" << (rarity ? rarity->name : std::string("?")) << "]";
        }
    }
    return out.str();
}

std::string sheetCard(const repository::Catalog& cat,
                      const model::CharacterSheet& sheet) {
    const model::Character& ch = sheet.character;
    std::ostringstream out;
    out << "«" << ch.name << "» [" << worldName(cat, ch.worldId) << ", "
        << className(cat, ch.classId) << "]\n";
    out << "Уровень: " << ch.level << ", мана: " << ch.mana << "/"
        << sheet.maxMana() << "\n";
    // Уровень совершенствования (правило Псевдонора): вычисляется по
    // изученным древним «Основной»-навыкам и в БД не хранится. Показываем
    // всем персонажам — режим Псевдонора может наступить для любого.
    out << "Совершенствование: "
        << game::ClassRules::perfectionLevel(sheet, cat) << "\n";
    // Три валюты (рр, сс, L) независимы — показываем все.
    out << "Деньги: " << ch.moneyPp << " рр, " << ch.moneyCc << " сс, "
        << ch.legendariumAmount << " L\n";
    if (!sheet.branchPoints.empty()) {
        out << "Очки прокачки:";
        for (const auto& [classId, spent] : sheet.branchPoints)
            out << " " << className(cat, classId) << " " << spent << ";";
        out << "\n";
    }
    if (sheet.pendingCircleChoice)
        out << "Нужно выбрать начальный круг магии (шаг создания).\n";
    out << equipmentBlock(cat, sheet) << "\n";
    out << "Навыки (" << sheet.skillIds.size()
        << "): " << namesOf(cat.skills, cat.skillIdx, sheet.skillIds) << "\n";
    out << "Заклинания (" << sheet.spellIds.size()
        << "): " << namesOf(cat.spells, cat.spellIdx, sheet.spellIds) << "\n";
    // Артефакты: владеемые, у надетых указан слот.
    out << "Артефакты (" << sheet.artifactIds.size() << "):";
    if (sheet.artifactIds.empty()) {
        out << " —\n";
    } else {
        for (const int id : sheet.artifactIds) {
            const model::Artifact* artifact =
                repository::byId(cat.artifacts, cat.artifactIdx, id);
            out << " " << (artifact ? artifact->name : std::string("?"));
            bool equipped = false;
            for (const auto& [slotId, artifactId] : sheet.artifactSlots) {
                if (artifactId != id) continue;
                const model::ArtifactSlot* slot = repository::byId(
                    cat.artifactSlots, cat.artifactSlotIdx, slotId);
                out << " (слот: " << (slot ? slot->name : std::string("?"))
                    << ")";
                equipped = true;
                break;
            }
            if (!equipped) out << " (не надет)";
            out << ";";
        }
        out << "\n";
    }
    out << "Лошади (" << sheet.horseIds.size()
        << "): " << namesOf(cat.horses, cat.horseIdx, sheet.horseIds);
    return out.str();
}

std::string listPage(const std::string& title,
                     const std::vector<std::string>& lines, std::size_t page,
                     std::size_t pageSize) {
    const std::size_t total =
        lines.empty() ? 1 : (lines.size() + pageSize - 1) / pageSize;
    const std::size_t current = std::min(page, total - 1);
    std::ostringstream out;
    out << title << "\n";
    const std::size_t begin = current * pageSize;
    const std::size_t end = std::min(lines.size(), begin + pageSize);
    for (std::size_t i = begin; i < end; ++i) out << lines[i] << "\n";
    if (total > 1)
        out << "стр. " << (current + 1) << "/" << total;
    return out.str();
}

}  // namespace bot::views
