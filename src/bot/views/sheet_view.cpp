#include "views/sheet_view.hpp"

#include "ClassRules.hpp"

#include <algorithm>
#include <array>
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

// Полоска маны: 10 клеток, заполнение пропорционально текущему запасу.
std::string manaBar(int current, int maximum) {
    constexpr int kCells = 10;
    const int filled = maximum > 0
                           ? std::clamp(current * kCells / maximum, 0, kCells)
                           : 0;
    std::string bar;
    for (int i = 0; i < kCells; ++i) bar += i < filled ? "█" : "░";
    return bar;
}

// Псевдонор — второй мир со своей системой навыков (Легендариум, без очков
// прокачки). В листе его навыки собраны в отдельную группу, чтобы длинные
// лестницы «Древнего мастерства»/«Владения оружием» не смешивались с
// классовыми. Имя мира — конвенция проекта (см. TrainingService/ClassRules).
const model::World* pseudonorWorld(const repository::Catalog& cat) {
    for (const auto& world : cat.worlds)
        if (world.name == "Псевдонор") return &world;
    return nullptr;
}

// Группа навыков листа: номер для сортировки и заголовок. Порядок групп —
// родная ветка (0), прочие ветки (100 + id класса), безклассовые (800),
// Псевдонор (900): его длинные лестницы не должны разрывать классовую ветку.
int groupOrderOf(const model::CharacterSheet& sheet, const model::Skill& skill,
                 const model::World* pseudonor) {
    if (pseudonor && skill.worldId == pseudonor->id) return 900;
    if (!skill.classId) return 800;
    return *skill.classId == sheet.character.classId.value_or(0)
               ? 0
               : 100 + *skill.classId;
}

// Категория навыка римскими: в правилах категории нумеруются I..VI.
std::string romanCategory(int value) {
    static const char* const kRoman[6] = {"I", "II", "III", "IV", "V", "VI"};
    return value >= 1 && value <= 6 ? kRoman[value - 1]
                                    : std::to_string(value);
}

std::string groupTitleOf(const repository::Catalog& cat,
                         const model::Skill& skill,
                         const model::World* pseudonor) {
    if (pseudonor && skill.worldId == pseudonor->id) return pseudonor->name;
    if (skill.classId) return className(cat, skill.classId);
    return worldName(cat, skill.worldId);
}

}  // namespace

std::string count(int value, const char* one, const char* few,
                  const char* many) {
    // Русское согласование: 1 навык, 2 навыка, 5 навыков (кроме 11..14).
    const int tail = value % 100;
    const int last = value % 10;
    const char* form = many;
    if (tail < 11 || tail > 14) {
        if (last == 1) form = one;
        else if (last >= 2 && last <= 4) form = few;
    }
    return std::to_string(value) + " " + form;
}

std::string equipmentBlock(const repository::Catalog& cat,
                           const model::CharacterSheet& sheet) {
    if (sheet.equipment.empty()) return "Экипировка: ничего не надето.";
    std::string out = "Экипировка: ";
    bool first = true;
    for (const auto& [slotId, instanceId] : sheet.equipment) {
        const model::EquipmentSlot* slot =
            repository::byId(cat.equipmentSlots, cat.equipmentSlotIdx, slotId);
        const model::ItemInstance* item = sheet.findItem(instanceId);
        if (!first) out += " · ";
        first = false;
        const model::ItemTemplate* tpl =
            item ? repository::byId(cat.items, cat.itemIdx, item->templateId)
                 : nullptr;
        out += tpl ? tpl->name : std::string("?");
        out += " (";
        out += slot ? slot->name : std::string("?");
        out += ")";
    }
    return out;
}

std::vector<int> collapsedSkills(const repository::Catalog& cat,
                                 const model::CharacterSheet& sheet,
                                 const game::SkillFamilies& families) {
    std::vector<int> shown = families.collapse(sheet);
    const model::World* pseudonor = pseudonorWorld(cat);
    // Сортировка по группе, затем по имени: в листе семейства идут
    // отдельными строками, одиночные — компактным перечислением.
    std::sort(shown.begin(), shown.end(), [&](int a, int b) {
        const model::Skill* sa = repository::byId(cat.skills, cat.skillIdx, a);
        const model::Skill* sb = repository::byId(cat.skills, cat.skillIdx, b);
        if (!sa || !sb) return a < b;
        const int oa = groupOrderOf(sheet, *sa, pseudonor);
        const int ob = groupOrderOf(sheet, *sb, pseudonor);
        if (oa != ob) return oa < ob;
        if (sa->name != sb->name) return sa->name < sb->name;
        return a < b;
    });
    return shown;
}

std::string skillsSection(const repository::Catalog& cat,
                          const model::CharacterSheet& sheet,
                          const game::SkillFamilies& families) {
    const std::vector<int> shown = collapsedSkills(cat, sheet, families);
    if (shown.empty()) return "📚 Навыки: —";

    const model::World* pseudonor = pseudonorWorld(cat);
    // «Семейство» в шапке — только ступенчатые линии; одиночные навыки
    // считаются навыками, а не строками, чтобы шапка не путала.
    int familyLines = 0;
    for (const int id : shown)
        if (families.sizeOf(id) > 1) ++familyLines;

    std::ostringstream out;
    out << "📚 Навыки — ";
    // «0 семейств» у персонажа из одних одиночных навыков не пишем.
    if (familyLines > 0)
        out << count(familyLines, "семейство", "семейства", "семейств")
            << " · ";
    out << count(static_cast<int>(sheet.skillIds.size()), "навык", "навыка",
                 "навыков");
    if (familyLines > 0) out << " (показана высшая ступень)";

    // Группы идут подряд (список уже отсортирован по группе): заголовок
    // печатается при смене группы.
    int current = -1;
    for (const int id : shown) {
        const model::Skill* skill =
            repository::byId(cat.skills, cat.skillIdx, id);
        if (!skill) continue;
        const int order = groupOrderOf(sheet, *skill, pseudonor);
        if (order != current) {
            current = order;
            out << "\n" << groupTitleOf(cat, *skill, pseudonor);
        }
        out << (families.sizeOf(id) > 1 ? "\n  " : "\n  · ") << skill->name;
    }
    return out.str();
}

std::string skillLadder(const model::CharacterSheet& sheet,
                        const game::SkillFamilies& families, int skillId) {
    const game::SkillFamily* family = families.familyOf(skillId);
    if (!family) return "ступеней нет";
    std::string out;
    for (const int member : family->skillIds) {
        if (!out.empty()) out += " · ";
        out += std::to_string(families.stageOf(member));
        out += sheet.hasSkill(member) ? " ✓" : " ✗";
    }
    return out;
}

std::string skillCard(const repository::Catalog& cat,
                      const model::CharacterSheet& sheet,
                      const game::SkillFamilies& families, int skillId) {
    const model::Skill* skill =
        repository::byId(cat.skills, cat.skillIdx, skillId);
    if (!skill) return "Навык не найден в справочнике.";

    std::ostringstream out;
    out << "📖 «" << skill->name << "»\n";
    out << "Ветка: "
        << (skill->classId ? className(cat, skill->classId)
                           : worldName(cat, skill->worldId));
    const model::SkillType* type =
        repository::byId(cat.skillTypes, cat.skillTypeIdx, skill->typeId);
    if (type) out << " · Тип: " << type->name;
    if (skill->category)
        out << " · Категория " << romanCategory(*skill->category);
    out << "\n";

    const bool known = sheet.hasSkill(skillId);
    if (known)
        out << "Статус: изучен.\n";
    else if (const int higher = families.topKnownId(sheet, skillId))
        // Высшая ступень семейства перекрывает эту — покупать не нужно.
        out << "Статус: перекрыт высшей ступенью.\n";
    else
        out << "Статус: не изучен.\n";

    out << "Ступени: " << skillLadder(sheet, families, skillId) << "\n";

    if (!skill->requiredSkillIds.empty()) {
        out << "Требования:";
        for (const int requiredId : skill->requiredSkillIds) {
            const model::Skill* required =
                repository::byId(cat.skills, cat.skillIdx, requiredId);
            out << " «" << (required ? required->name : std::string("?"))
                << "»" << (families.knowsAtLeast(sheet, requiredId) ? " ✓"
                                                                    : " ✗")
                << ";";
        }
        out << "\n";
    }
    if (!skill->customRequirements.empty()) {
        out << "Текстовые требования (решает гейммастер):";
        for (const std::string& custom : skill->customRequirements)
            out << " «" << custom << "»;";
        out << "\n";
    }
    if (!skill->description.empty()) out << skill->description << "\n";
    out << "Проверка обучения: /train " << skill->name;
    return out.str();
}

std::string sheetCard(const repository::Catalog& cat,
                      const model::CharacterSheet& sheet) {
    const game::SkillFamilies families(cat);
    return sheetCard(cat, sheet, families);
}

std::string sheetCard(const repository::Catalog& cat,
                      const model::CharacterSheet& sheet,
                      const game::SkillFamilies& families) {
    const model::Character& ch = sheet.character;
    std::ostringstream out;
    out << "🎭 «" << ch.name << "» · " << className(cat, ch.classId) << " · "
        << worldName(cat, ch.worldId) << "\n";
    out << "Ур. " << ch.level << " · Совершенствование "
        << game::ClassRules::perfectionLevel(sheet, cat) << " · Мана "
        << ch.mana << "/" << sheet.maxMana() << " "
        << manaBar(ch.mana, sheet.maxMana()) << "\n";
    // Три валюты (рр, сс, L) независимы — показываем все.
    out << "💰 " << ch.moneyPp << " рр · " << ch.moneyCc << " сс · "
        << ch.legendariumAmount << " L\n";
    if (!sheet.branchPoints.empty()) {
        out << "Очки прокачки:";
        for (const auto& [classId, spent] : sheet.branchPoints)
            out << " " << className(cat, classId) << " " << spent << "/"
                << game::ClassRules::pointPool(classId);
        out << "\n";
    }
    if (sheet.pendingCircleChoice)
        out << "Нужно выбрать начальный круг магии (шаг создания).\n";
    out << equipmentBlock(cat, sheet) << "\n";
    out << skillsSection(cat, sheet, families) << "\n";
    out << "✨ Заклинания (" << sheet.spellIds.size()
        << "): " << namesOf(cat.spells, cat.spellIdx, sheet.spellIds) << "\n";
    // Артефакты: владеемые, у надетых указан слот. Формат — как у
    // экипировки: «предмет (слот)» через «·», чтобы не тянуть лист.
    out << "💎 Артефакты (" << sheet.artifactIds.size() << "):";
    if (sheet.artifactIds.empty()) {
        out << " —\n";
    } else {
        out << " ";
        for (std::size_t i = 0; i < sheet.artifactIds.size(); ++i) {
            const int id = sheet.artifactIds[i];
            const model::Artifact* artifact =
                repository::byId(cat.artifacts, cat.artifactIdx, id);
            if (i) out << " · ";
            out << (artifact ? artifact->name : std::string("?"));
            bool equipped = false;
            for (const auto& [slotId, artifactId] : sheet.artifactSlots) {
                if (artifactId != id) continue;
                const model::ArtifactSlot* slot = repository::byId(
                    cat.artifactSlots, cat.artifactSlotIdx, slotId);
                out << " (" << (slot ? slot->name : std::string("?")) << ")";
                equipped = true;
                break;
            }
            if (!equipped) out << " (не надет)";
        }
        out << "\n";
    }
    out << "🐎 Лошади (" << sheet.horseIds.size()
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
