#include "views/catalog_views.hpp"

#include <sstream>

namespace bot::views {

namespace {

// Имя мира/редкости/класса по id; "—" при отсутствии записи.
std::string nameOf(const std::string* name) { return name ? *name : "—"; }

// Имена элементов по id через запятую; пустой вектор → "—".
std::string elementsLine(const repository::Catalog& cat,
                         const std::vector<int>& ids) {
    std::string out;
    for (const int id : ids) {
        const model::Element* e =
            repository::byId(cat.elements, cat.elementIdx, id);
        if (!out.empty()) out += ", ";
        out += nameOf(e ? &e->name : nullptr);
    }
    return out.empty() ? "—" : out;
}

// Имена фракций по id через запятую.
std::string fractionsLine(const repository::Catalog& cat,
                          const std::vector<int>& ids) {
    std::string out;
    for (const int id : ids) {
        const model::Fraction* f =
            repository::byId(cat.fractions, cat.fractionIdx, id);
        if (!out.empty()) out += ", ";
        out += nameOf(f ? &f->name : nullptr);
    }
    return out.empty() ? "—" : out;
}

// Перевод строки + строка, если значение непустое (для «опциональных» полей).
std::string optionalLine(const std::string& label, const std::string& value) {
    return value.empty() ? "" : "\n" + label + ": " + value;
}

// Цена предмета/лошади: сначала cost_status — при «normal» выводим сумму
// с валютой мира(world_id): Атанор — рр, Псевдонор и прочие — сс; иначе
// выводим саму пометку («Не продается», «Договорная цена», …).
std::string costLine(const repository::Catalog& cat,
                     const std::optional<int>& cost,
                     const std::string& costStatus, int worldId) {
    if (!costStatus.empty() && costStatus != "normal") return costStatus;
    if (!cost) return "не продаётся";
    const model::World* world =
        repository::byId(cat.worlds, cat.worldIdx, worldId);
    const bool athanor = world && world->name == "Атанор";
    return std::to_string(*cost) + (athanor ? " рр" : " сс");
}

}  // namespace

std::string truncate(const std::string& text, std::size_t limit) {
    // Лимит Telegram — 4096; оставляем запас на служебный текст.
    if (text.size() <= limit) return text;
    // Резать нужно по границе кодпоинта UTF-8: отступаем назад, пока
    // очередной байт не окажется началом символа (continuation-байты —
    // 10xxxxxx). Отрезание посреди многобайтового символа («—» = E2 80 94)
    // даёт невалидный UTF-8, и Telegram отклоняет сообщение целиком
    // (json.exception.type_error.316 аля «invalid UTF-8 byte»).
    std::size_t len = limit - 1;
    while (len > 0 &&
           (static_cast<unsigned char>(text[len]) & 0xC0) == 0x80)
        --len;
    return text.substr(0, len) + "…";
}

std::string worldName(const repository::Catalog& cat, int worldId) {
    const model::World* w = repository::byId(cat.worlds, cat.worldIdx, worldId);
    return nameOf(w ? &w->name : nullptr);
}

std::string rarityName(const repository::Catalog& cat, int rarityId) {
    const model::Rarity* r =
        repository::byId(cat.rarities, cat.rarityIdx, rarityId);
    return nameOf(r ? &r->name : nullptr);
}

std::string itemCard(const repository::Catalog& cat,
                     const model::ItemTemplate& item) {
    std::ostringstream out;
    out << item.name << " [" << worldName(cat, item.worldId) << ", "
        << rarityName(cat, item.rarityId) << "]\n";
    out << "Цена: " << costLine(cat, item.cost, item.costStatus, item.worldId);
    if (item.equipmentTypeId) {
        const model::EquipmentType* type = repository::byId(
            cat.equipmentTypes, cat.equipmentTypeIdx, *item.equipmentTypeId);
        out << optionalLine("Тип экипировки",
                            type ? type->name : std::string("?"));
    }
    out << optionalLine("Стихии", elementsLine(cat, item.elementIds));
    out << optionalLine("Продажа (фракции)", fractionsLine(cat, item.fractionIds));
    if (!item.requiredStones.empty()) {
        out << "\nКамни:";
        for (const auto& [stoneId, count] : item.requiredStones) {
            const model::Stone* s =
                repository::byId(cat.stones, cat.stoneIdx, stoneId);
            out << " " << (s ? s->name : std::string("?")) << " x" << count
                << ";";
        }
    }
    out << optionalLine("Описание", item.description);
    return out.str();
}

std::string skillCard(const repository::Catalog& cat,
                      const model::Skill& skill) {
    std::ostringstream out;
    out << skill.name << " [" << worldName(cat, skill.worldId);
    const model::CharacterClass* cls =
        skill.classId
            ? repository::byId(cat.classes, cat.classIdx, *skill.classId)
            : nullptr;
    out << ", " << (cls ? cls->name : std::string("без класса"));
    const model::SkillType* type =
        repository::byId(cat.skillTypes, cat.skillTypeIdx, skill.typeId);
    out << ", " << (type ? type->name : std::string("?")) << "]\n";
    if (skill.category)
        out << "Категория: " << *skill.category
            << (skill.step ? ", ступень: " + std::to_string(*skill.step) : "")
            << "\n";
    if (skill.legendariumCost)
        out << "Цена (Легендариум): " << *skill.legendariumCost << " L\n";
    if (!skill.requiredSkillIds.empty()) {
        out << "Требования:";
        for (const int id : skill.requiredSkillIds) {
            const model::Skill* req =
                repository::byId(cat.skills, cat.skillIdx, id);
            out << " " << (req ? req->name : std::string("?")) << ";";
        }
        out << "\n";
    }
    for (const std::string& custom : skill.customRequirements)
        out << "Требование: " << custom << "\n";
    out << "Описание: " << skill.description;
    return out.str();
}

std::string spellCard(const repository::Catalog& cat,
                      const model::Spell& spell) {
    std::ostringstream out;
    out << spell.name << " [" << worldName(cat, spell.worldId);
    const model::SpellType* type =
        repository::byId(cat.spellTypes, cat.spellTypeIdx, spell.spellTypeId);
    out << ", " << (type ? type->name : std::string("?"))
        << ", уровень " << spell.level << "]\n";
    out << optionalLine("Стихии", elementsLine(cat, spell.elementIds));
    out << optionalLine("Описание", spell.description);
    return out.str();
}

std::string creatureCard(const repository::Catalog& cat,
                         const model::Creature& creature) {
    std::ostringstream out;
    out << creature.name << " [" << worldName(cat, creature.worldId)
        << ", уровень " << creature.level << "]\n";
    out << optionalLine("Фракции", fractionsLine(cat, creature.fractionIds));
    out << optionalLine("Дроп", creature.dropText);
    out << optionalLine("Описание", creature.description);
    return out.str();
}

std::string fractionCard(const repository::Catalog& cat,
                         const model::Fraction& fraction) {
    std::ostringstream out;
    out << fraction.name << " [" << worldName(cat, fraction.worldId) << ", "
        << fraction.race << "]\n";
    out << "Ресурсы: " << fraction.resources << ", сила: " << fraction.power
        << ", магия: " << fraction.magic << ", техника: " << fraction.tech
        << ", дружба: " << fraction.friendship << "\n";
    out << optionalLine("Место", fraction.place);
    out << optionalLine("Столица", fraction.capital);
    out << optionalLine("Описание", fraction.description);
    return out.str();
}

std::string horseCard(const repository::Catalog& cat,
                      const model::Horse& horse) {
    std::ostringstream out;
    out << horse.name << " [" << worldName(cat, horse.worldId) << ", "
        << rarityName(cat, horse.rarityId) << "]\n";
    out << "Цена: " << costLine(cat, horse.cost, horse.costStatus,
                                horse.worldId) << "\n";
    out << optionalLine("Стихии", elementsLine(cat, horse.elementIds));
    out << optionalLine("Описание", horse.description);
    return out.str();
}

std::string stoneCard(const repository::Catalog& cat,
                      const model::Stone& stone) {
    std::ostringstream out;
    out << stone.name << " [" << rarityName(cat, stone.rarityId) << "]\n";
    out << optionalLine("Описание", stone.description);
    return out.str();
}

std::string potionCard(const repository::Catalog& cat,
                       const model::Potion& potion) {
    std::ostringstream out;
    out << potion.name << " [" << worldName(cat, potion.worldId) << ", "
        << potion.count << " шт.]\n";
    out << optionalLine("Рецепт", potion.recipy);
    out << optionalLine("Описание", potion.description);
    return out.str();
}

std::string artifactCard(const repository::Catalog& cat,
                         const model::Artifact& artifact) {
    std::ostringstream out;
    out << artifact.name << " [";
    const model::ArtifactSlot* slot =
        repository::byId(cat.artifactSlots, cat.artifactSlotIdx,
                         artifact.slotId);
    out << (slot ? slot->name : std::string("?"));
    if (artifact.rarityId)
        out << ", " << rarityName(cat, *artifact.rarityId);
    if (artifact.groupId) {
        const model::ArtifactGroup* group = repository::byId(
            cat.artifactGroups, cat.artifactGroupIdx, *artifact.groupId);
        out << ", группа: " << (group ? group->name : std::string("?"));
    }
    out << "]\n";
    if (!artifact.worldIds.empty()) {
        out << "Доступен в мирах:";
        for (const int id : artifact.worldIds)
            out << " " << worldName(cat, id) << ";";
        out << "\n";
    }
    out << optionalLine("Описание", artifact.description);
    return out.str();
}

std::string itemLine(const repository::Catalog& cat,
                     const model::ItemTemplate& item) {
    return std::to_string(item.id) + ". " + item.name + " [" +
           worldName(cat, item.worldId) + ", " +
           rarityName(cat, item.rarityId) + "]";
}

std::string skillLine(const repository::Catalog& cat,
                      const model::Skill& skill) {
    return std::to_string(skill.id) + ". " + skill.name + " [" +
           worldName(cat, skill.worldId) + "]";
}

std::string spellLine(const repository::Catalog& cat,
                      const model::Spell& spell) {
    return std::to_string(spell.id) + ". " + spell.name + " [" +
           worldName(cat, spell.worldId) + ", ур. " +
           std::to_string(spell.level) + "]";
}

std::string creatureLine(const repository::Catalog& cat,
                         const model::Creature& creature) {
    return std::to_string(creature.id) + ". " + creature.name + " [" +
           worldName(cat, creature.worldId) + ", ур. " +
           std::to_string(creature.level) + "]";
}

std::string fractionLine(const repository::Catalog& cat,
                         const model::Fraction& fraction) {
    return std::to_string(fraction.id) + ". " + fraction.name + " [" +
           worldName(cat, fraction.worldId) + ", " + fraction.race + "]";
}

std::string horseLine(const repository::Catalog& cat,
                      const model::Horse& horse) {
    return std::to_string(horse.id) + ". " + horse.name + " [" +
           worldName(cat, horse.worldId) + ", " +
           rarityName(cat, horse.rarityId) + "]";
}

std::string stoneLine(const repository::Catalog& cat,
                      const model::Stone& stone) {
    return std::to_string(stone.id) + ". " + stone.name + " [" +
           rarityName(cat, stone.rarityId) + "]";
}

std::string potionLine(const repository::Catalog& cat,
                       const model::Potion& potion) {
    return std::to_string(potion.id) + ". " + potion.name + " [" +
           worldName(cat, potion.worldId) + "]";
}

std::string artifactLine(const repository::Catalog& cat,
                         const model::Artifact& artifact) {
    const model::ArtifactSlot* slot =
        repository::byId(cat.artifactSlots, cat.artifactSlotIdx,
                         artifact.slotId);
    return std::to_string(artifact.id) + ". " + artifact.name + " [" +
           (slot ? slot->name : std::string("?")) + "]";
}

}  // namespace bot::views
