#include "views/sheet_view.hpp"

#include "ClassRules.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>

namespace bot::views {

namespace {

std::string worldName(const repository::Catalog& cat, int worldId) {
    const model::World* w = repository::byId(cat.worlds, cat.worldIdx, worldId);
    return w ? w->name : "—";
}

// Мир 0 — «вне мира»: вещь без владельца/склада (item_instance.world_id
// NULL) или предмет, потерявший мир.
std::string worldLabel(const repository::Catalog& cat, int worldId) {
    return worldId == 0 ? "вне мира" : worldName(cat, worldId);
}

std::string className(const repository::Catalog& cat,
                      const std::optional<int>& classId) {
    if (!classId) return "—";
    const model::CharacterClass* cls =
        repository::byId(cat.classes, cat.classIdx, *classId);
    return cls ? cls->name : "—";
}

// Конвенция проекта: Атанор — рр, остальные миры — сс (см.
// CharacterService::worldWallet, /wallet и цены обучения).
bool isAthanor(const repository::Catalog& cat, int worldId) {
    return worldName(cat, worldId) == "Атанор";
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

// Имя мира, которому принадлежит сс-кошелёк (Псевдонор), для второй
// строки кошелька.
std::string ccWorldName(const repository::Catalog& cat) {
    const model::World* pseudonor = pseudonorWorld(cat);
    return pseudonor ? pseudonor->name : std::string("другом мире");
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


std::string rarityName(const repository::Catalog& cat, int rarityId) {
    const model::Rarity* rarity =
        repository::byId(cat.rarities, cat.rarityIdx, rarityId);
    return rarity ? rarity->name : "?";
}

std::string slotName(const repository::Catalog& cat, int slotId) {
    const model::EquipmentSlot* slot =
        repository::byId(cat.equipmentSlots, cat.equipmentSlotIdx, slotId);
    return slot ? slot->name : "?";
}

std::string artifactSlotName(const repository::Catalog& cat, int slotId) {
    const model::ArtifactSlot* slot =
        repository::byId(cat.artifactSlots, cat.artifactSlotIdx, slotId);
    return slot ? slot->name : "?";
}

// Стихии заклинания через запятую.
std::string elementsLine(const repository::Catalog& cat,
                         const std::vector<int>& elementIds) {
    std::string out;
    for (const int id : elementIds) {
        const model::Element* element =
            repository::byId(cat.elements, cat.elementIdx, id);
        if (!out.empty()) out += ", ";
        out += element ? element->name : std::string("?");
    }
    return out;
}

// Категория навыка римскими: в правилах категории нумеруются I..VI.
std::string romanCategory(int value) {
    static const char* const kRoman[6] = {"I", "II", "III", "IV", "V", "VI"};
    return value >= 1 && value <= 6 ? kRoman[value - 1]
                                    : std::to_string(value);
}

// Группа навыков листа: номер для сортировки и заголовок. Порядок групп —
// родная ветка (0), прочие ветки (100 + id класса), безклассовые (800),
// Псевдонор (900): его длинные лестницы не должны разрывать классовую ветку.
// Дополнительные навыки идут отдельными группами после всех (2000 + мир).
int branchOrderOf(const model::CharacterSheet& sheet,
                  const model::Skill& skill, const model::World* pseudonor) {
    if (pseudonor && skill.worldId == pseudonor->id) return 900;
    if (!skill.classId) return 800;
    return *skill.classId == sheet.character.classId.value_or(0)
               ? 0
               : 100 + *skill.classId;
}

// Стоимость заклинания в мане одной строкой.
std::string manaCostText(int level) {
    return count(game::ClassRules::spellManaCost(level), "мана", "маны",
                 "маны");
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

std::string itemName(const repository::Catalog& cat, int templateId) {
    const model::ItemTemplate* item =
        repository::byId(cat.items, cat.itemIdx, templateId);
    return item ? item->name : std::string("?");
}

std::vector<ItemGroup> groupItems(const repository::Catalog& cat,
                                  const model::CharacterSheet& sheet) {
    // Одинаковые вещи (один шаблон) показываются одной строкой с «×N».
    std::map<int, ItemGroup> byTemplate;
    for (const model::ItemInstance& item : sheet.items) {
        ItemGroup& group = byTemplate[item.templateId];
        group.templateId = item.templateId;
        group.instanceIds.push_back(item.id);
    }
    std::vector<ItemGroup> out;
    out.reserve(byTemplate.size());
    for (auto& [templateId, group] : byTemplate) {
        std::sort(group.instanceIds.begin(), group.instanceIds.end());
        out.push_back(std::move(group));
    }
    // По имени шаблона — предсказуемый порядок списка вещей.
    std::sort(out.begin(), out.end(), [&cat](const ItemGroup& a,
                                             const ItemGroup& b) {
        const std::string nameA = itemName(cat, a.templateId);
        const std::string nameB = itemName(cat, b.templateId);
        if (nameA != nameB) return nameA < nameB;
        return a.templateId < b.templateId;
    });
    return out;
}

std::string moneyBlock(const repository::Catalog& cat,
                       const model::CharacterSheet& sheet) {
    const model::Character& ch = sheet.character;
    std::ostringstream out;
    out << "💰 ";
    if (isAthanor(cat, ch.worldId)) {
        out << ch.moneyPp << " рр";
        if (ch.moneyCc != 0 || ch.legendariumAmount != 0) {
            out << "\n   в " << ccWorldName(cat) << ": " << ch.moneyCc
                << " сс";
            if (ch.legendariumAmount != 0)
                out << " · " << ch.legendariumAmount << " L";
        }
    } else {
        out << ch.moneyCc << " сс";
        if (ch.legendariumAmount != 0)
            out << " · " << ch.legendariumAmount << " L";
        if (ch.moneyPp != 0)
            out << "\n   в Атаноре: " << ch.moneyPp << " рр";
    }
    return out.str();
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
        const int oa = branchOrderOf(sheet, *sa, pseudonor);
        const int ob = branchOrderOf(sheet, *sb, pseudonor);
        if (oa != ob) return oa < ob;
        if (sa->name != sb->name) return sa->name < sb->name;
        return a < b;
    });
    return shown;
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

namespace {

// Экран «Навыки»: id типа навыка по имени справочника
// («Фундаментальный»/«Основной»/«Дополнительный»); 0 — тип не найден.
int skillTypeIdByName(const repository::Catalog& cat, const char* name) {
    for (const model::SkillType& type : cat.skillTypes)
        if (type.name == name) return type.id;
    return 0;
}

// Первое число в названии навыка после фиксированной основы
// («Архимагия 3-его уровня» → «Архимагия 3»). Само название старой ступени
// в ТЗ сворачивается до числа, как у высоких ступеней.
std::string archmagicLabel(const std::string& name) {
    const std::size_t digits = name.find_first_of("0123456789");
    if (digits == std::string::npos) return name;
    std::size_t end = digits;
    while (end < name.size() &&
           (std::isdigit(static_cast<unsigned char>(name[end]))))
        ++end;
    return name.substr(0, digits) + " " + name.substr(digits, end - digits);
}

std::string skillNameOf(const repository::Catalog& cat, int id) {
    const model::Skill* skill =
        repository::byId(cat.skills, cat.skillIdx, id);
    return skill ? skill->name : std::string("?");
}

// Группа навыков одной ветки класса на экране «Навыки».
struct SummaryBranch {
    std::string talent;      // шапка группы — высшая ступень таланта
    std::vector<int> athanor;   // атанорские основные
    std::vector<int> ancient;   // псевдонорские основные той же ветки
    std::vector<int> extra;     // дополнительные (кроме Архимагии)
    std::string archmagic;      // «Архимагия N» — рядом с талантом Мага
};

}  // namespace

std::string skillsSummary(const repository::Catalog& cat,
                          const model::CharacterSheet& sheet,
                          const game::SkillFamilies& families) {
    const model::Character& ch = sheet.character;
    const std::optional<int> native = ch.classId;

    // Свёрнутый список ступеней; порядок в группе — по id (порядок
    // справочника, он же порядок изучения в листе).
    std::vector<int> shown = families.collapse(sheet);
    std::sort(shown.begin(), shown.end());

    const int fundamentalType = skillTypeIdByName(cat, "Фундаментальный");
    const int additionalType = skillTypeIdByName(cat, "Дополнительный");
    const model::World* pseudonor = pseudonorWorld(cat);

    std::map<int, SummaryBranch> branches;  // id класса -> группа
    std::vector<int> ancientWorldless;      // «Древнее мастерство 1–5» и т.п.
    std::vector<int> other;                 // навыки без классовой ветки
    for (const int id : shown) {
        const model::Skill* skill =
            repository::byId(cat.skills, cat.skillIdx, id);
        if (!skill) continue;
        // Древние навыки без ветки — отдельная группа «Псевдонор».
        if (pseudonor && skill->worldId == pseudonor->id && !skill->classId) {
            ancientWorldless.push_back(id);
            continue;
        }
        if (!skill->classId) {
            other.push_back(id);
            continue;
        }
        SummaryBranch& branch = branches[*skill->classId];
        if (additionalType && skill->typeId == additionalType) {
            // Исключение ТЗ: Архимагия выводится рядом с талантом мага.
            if (skill->name.rfind("Архимагия", 0) == 0)
                branch.archmagic = archmagicLabel(skill->name);
            else
                branch.extra.push_back(id);
        } else if (fundamentalType && skill->typeId == fundamentalType) {
            if (branch.talent.empty()) branch.talent = skill->name;
        } else if (pseudonor && skill->worldId == pseudonor->id) {
            branch.ancient.push_back(id);
        } else {
            branch.athanor.push_back(id);
        }
    }

    // Порядок групп: родная ветка, затем прочие по возрастанию id класса.
    std::vector<int> order;
    order.reserve(branches.size());
    for (const auto& [classId, branch] : branches) order.push_back(classId);
    std::sort(order.begin(), order.end(), [&native](int a, int b) {
        if (native) {
            const bool na = a == *native, nb = b == *native;
            if (na != nb) return na;
        }
        return a < b;
    });

    auto names = [&cat](const std::vector<int>& ids) {
        std::string out;
        for (const int id : ids) {
            if (!out.empty()) out += ", ";
            out += skillNameOf(cat, id);
        }
        return out;
    };

    std::ostringstream out;
    out << ch.name << "(" << ch.level << "/"
        << game::ClassRules::perfectionLevel(sheet, cat) << ") · "
        << className(cat, ch.classId) << " · "
        << worldName(cat, ch.worldId) << "\n";

    bool printed = false;
    for (const int classId : order) {
        const SummaryBranch& branch = branches.at(classId);
        printed = true;
        // Шапка — талантом; если талант не изучен, группа оглавлена
        // названием класса.
        out << (branch.talent.empty() ? className(cat, classId)
                                      : branch.talent);
        if (!branch.archmagic.empty()) out << " + " << branch.archmagic;
        out << "\n";
        if (!branch.athanor.empty()) out << names(branch.athanor) << "\n";
        if (!branch.ancient.empty()) out << names(branch.ancient) << "\n";
        if (!branch.extra.empty())
            out << "Доп навыки: " << names(branch.extra) << "\n";
    }
    if (!ancientWorldless.empty()) {
        printed = true;
        out << "Псевдонор\n" << names(ancientWorldless) << "\n";
    }
    if (!other.empty()) {
        printed = true;
        out << "Прочее\n" << names(other) << "\n";
    }
    if (!printed) out << "Навыки: —\n";
    return out.str();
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

std::string spellsScreen(const repository::Catalog& cat,
                         const model::CharacterSheet& sheet) {
    if (sheet.spellIds.empty())
        return "✨ Заклинаний нет.\nОбучение: /train <название>.";

    // Группировка по миру заклинания; внутри — по кругу и имени.
    std::map<int, std::vector<const model::Spell*>> byWorld;
    for (const int id : sheet.spellIds)
        if (const model::Spell* spell =
                repository::byId(cat.spells, cat.spellIdx, id))
            byWorld[spell->worldId].push_back(spell);
    for (auto& [worldId, spells] : byWorld)
        std::sort(spells.begin(), spells.end(),
                  [](const model::Spell* a, const model::Spell* b) {
                      if (a->level != b->level) return a->level < b->level;
                      return a->name < b->name;
                  });

    std::ostringstream out;
    out << "✨ Заклинания («" << sheet.character.name << "»): "
        << count(static_cast<int>(sheet.spellIds.size()), "заклинание",
                 "заклинания", "заклинаний")
        << "\n";
    for (const auto& [worldId, spells] : byWorld) {
        out << worldName(cat, worldId) << "\n";
        for (const model::Spell* spell : spells) {
            const model::SpellType* type = repository::byId(
                cat.spellTypes, cat.spellTypeIdx, spell->spellTypeId);
            out << "  · " << spell->name << " — "
                << (type ? type->name : std::string("?")) << ", "
                << romanCategory(spell->level) << " круг";
            if (const std::string elements =
                    elementsLine(cat, spell->elementIds);
                !elements.empty())
                out << ", " << elements;
            out << ", " << manaCostText(spell->level) << "\n";
        }
    }
    out << "Стоимость — мана на использование (правила кругов).";
    return out.str();
}

std::string armyScreen(const repository::Catalog& cat,
                       const model::CharacterSheet& sheet) {
    std::ostringstream out;
    out << "🐎 Армия («" << sheet.character.name << "», "
        << worldName(cat, sheet.character.worldId) << "): "
        << count(static_cast<int>(sheet.horseIds.size()), "лошадь", "лошади",
                 "лошадей")
        << "\n";
    if (sheet.horseIds.empty()) {
        out << "Лошадей нет.";
        return out.str();
    }
    for (const int id : sheet.horseIds) {
        const model::Horse* horse =
            repository::byId(cat.horses, cat.horseIdx, id);
        if (!horse) continue;
        out << "· " << horse->name << " ["
            << rarityName(cat, horse->rarityId) << "]";
        if (!horse->description.empty()) out << " — " << horse->description;
        out << "\n";
    }
    return out.str();
}

std::string elsewhereScreen(const repository::Catalog& cat,
                            const model::CharacterSheet& sheet, int worldId) {
    const model::Character& ch = sheet.character;
    std::ostringstream out;
    out << "🌍 «" << ch.name << "» — " << worldLabel(cat, worldId)
        << " (оставлено за порталом)\n";
    // Деньги этого мира: в Атаноре — рр, в остальных — сс + Легендариум.
    out << "💰 ";
    if (isAthanor(cat, worldId)) {
        out << ch.moneyPp << " рр\n";
    } else {
        out << ch.moneyCc << " сс";
        if (ch.legendariumAmount != 0)
            out << " · " << ch.legendariumAmount << " L";
        out << "\n";
    }

    const model::ElsewhereWorld* entry = sheet.elsewhereFor(worldId);
    if (!entry)
        return out.str() + "Здесь у персонажа ничего нет.";

    // Вещи: надетые — по слотам, прочие — списком.
    out << "🎒 Экипировка\n";
    if (entry->equipment.empty()) {
        out << "  ничего не надето\n";
    } else {
        for (const auto& [slotId, instanceId] : entry->equipment) {
            std::string name = "?";
            for (const model::ItemInstance& item : entry->items)
                if (item.id == instanceId) name = itemName(cat, item.templateId);
            out << "  " << slotName(cat, slotId) << ": " << name << "\n";
        }
    }

    // Прочие вещи, свёрнутые по шаблону.
    std::map<int, int> loose;  // template_id -> количество
    int looseCount = 0;
    for (const model::ItemInstance& item : entry->items) {
        bool worn = false;
        for (const auto& [slotId, instanceId] : entry->equipment)
            if (instanceId == item.id) worn = true;
        if (!worn) {
            ++loose[item.templateId];
            ++looseCount;
        }
    }
    out << "📦 Вещи (" << looseCount << "):";
    if (loose.empty()) {
        out << " —\n";
    } else {
        out << "\n";
        for (const auto& [templateId, amount] : loose) {
            out << "  · " << itemName(cat, templateId);
            if (amount > 1) out << " ×" << amount;
            out << "\n";
        }
    }

    out << "💎 Артефакты (" << entry->artifactIds.size() << "):";
    if (entry->artifactIds.empty()) {
        out << " —\n";
    } else {
        out << "\n";
        for (const int id : entry->artifactIds) {
            const model::Artifact* artifact =
                repository::byId(cat.artifacts, cat.artifactIdx, id);
            out << "  · " << (artifact ? artifact->name : std::string("?"));
            for (const auto& [slotId, wornId] : entry->artifactSlots)
                if (wornId == id)
                    out << " (" << artifactSlotName(cat, slotId) << ")";
            out << "\n";
        }
    }

    out << "🐎 Армия (" << entry->horseIds.size() << "): "
        << namesOf(cat.horses, cat.horseIdx, entry->horseIds) << "\n";
    return out.str();
}

std::string sheetCard(const repository::Catalog& cat,
                      const model::CharacterSheet& sheet) {
    const model::Character& ch = sheet.character;
    std::ostringstream out;
    out << "🎭 «" << ch.name << "»\n";
    out << className(cat, ch.classId) << " · " << worldName(cat, ch.worldId)
        << " · Ур. " << ch.level << "\n";
    out << "🪄 Мана " << ch.mana << "/" << sheet.maxMana() << " "
        << manaBar(ch.mana, sheet.maxMana()) << "\n";
    out << moneyBlock(cat, sheet);
    if (sheet.pendingCircleChoice)
        out << "\nНужно выбрать начальный круг магии (шаг создания).";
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
