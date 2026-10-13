#include "CatalogQuery.hpp"

#include <cctype>
#include <string>

namespace game {

namespace {

// Нижний регистр UTF-8: ASCII — через std::tolower, кириллические прописные
// (U+0410..U+042F А..Я и U+0401 Ё) — в строчные, прочие байты — без
// изменений. std::tolower в локали C кириллицу не меняет, поэтому она
// обрабатывается отдельно по кодовым точкам двухбайтовых пар D0/D1 xx.
std::string lowerUtf8(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        const unsigned char b = static_cast<unsigned char>(s[i]);
        if (b >= 0xD0 && b <= 0xD1 && i + 1 < s.size()) {
            const unsigned char b1 = static_cast<unsigned char>(s[i + 1]);
            if ((b1 & 0xC0) == 0x80) {  // двухбайтовая кириллическая пара
                const unsigned cp = ((b & 0x1F) << 6) | (b1 & 0x3F);
                unsigned lower = cp;
                if (cp >= 0x410 && cp <= 0x42F)
                    lower = cp + 0x20;  // А..Я -> а..я
                else if (cp == 0x401)
                    lower = 0x451;  // Ё -> ё
                if (lower != cp) {
                    out += static_cast<char>(0xC0 | (lower >> 6));
                    out += static_cast<char>(0x80 | (lower & 0x3F));
                    ++i;
                    continue;
                }
            }
        }
        out += static_cast<char>(std::tolower(b));
    }
    return out;
}

// Регистронезависимое подстроковое совпадение.
bool contains_ci(const std::string& text, const std::string& needle) {
    if (needle.empty()) return true;
    return lowerUtf8(text).find(lowerUtf8(needle)) != std::string::npos;
}

}  // namespace

std::vector<const model::ItemTemplate*>
findItems(const repository::Catalog& cat, const std::string& query,
          const ItemFilter& filter) {
    std::vector<const model::ItemTemplate*> out;
    for (const auto& item : cat.items) {
        if (filter.worldId != 0 && item.worldId != filter.worldId) continue;
        if (filter.rarityId != 0 && item.rarityId != filter.rarityId)
            continue;
        if (contains_ci(item.name, query) ||
            contains_ci(item.description, query))
            out.push_back(&item);
    }
    return out;
}

std::vector<const model::Creature*>
findCreatures(const repository::Catalog& cat, const std::string& query,
              int worldId) {
    std::vector<const model::Creature*> out;
    for (const auto& creature : cat.creatures) {
        if (worldId != 0 && creature.worldId != worldId) continue;
        if (contains_ci(creature.name, query) ||
            contains_ci(creature.description, query))
            out.push_back(&creature);
    }
    return out;
}

std::vector<const model::Fraction*>
findFractions(const repository::Catalog& cat, const std::string& query,
              int worldId) {
    std::vector<const model::Fraction*> out;
    for (const auto& fraction : cat.fractions) {
        if (worldId != 0 && fraction.worldId != worldId) continue;
        if (contains_ci(fraction.name, query) ||
            contains_ci(fraction.description, query))
            out.push_back(&fraction);
    }
    return out;
}

std::vector<const model::Skill*>
findSkills(const repository::Catalog& cat, const std::string& query,
           const SkillFilter& filter) {
    std::vector<const model::Skill*> out;
    for (const auto& skill : cat.skills) {
        // Навык без указанного класса не фильтруется по classId —
        // он подходит к любому классу.
        if (filter.classId != 0 && skill.classId &&
            *skill.classId != filter.classId)
            continue;
        if (filter.typeId != 0 && skill.typeId != filter.typeId) continue;
        if (contains_ci(skill.name, query) ||
            contains_ci(skill.description, query))
            out.push_back(&skill);
    }
    return out;
}

std::vector<const model::Spell*>
findSpells(const repository::Catalog& cat, const std::string& query,
           const SpellFilter& filter) {
    std::vector<const model::Spell*> out;
    for (const auto& spell : cat.spells) {
        if (filter.typeId != 0 && spell.spellTypeId != filter.typeId)
            continue;
        if (filter.level != 0 && spell.level != filter.level) continue;
        if (contains_ci(spell.name, query) ||
            contains_ci(spell.description, query))
            out.push_back(&spell);
    }
    return out;
}

std::vector<const model::Artifact*>
findArtifacts(const repository::Catalog& cat, const std::string& query,
              int slotId) {
    std::vector<const model::Artifact*> out;
    for (const auto& artifact : cat.artifacts) {
        if (slotId != 0 && artifact.slotId != slotId) continue;
        if (contains_ci(artifact.name, query) ||
            contains_ci(artifact.description, query))
            out.push_back(&artifact);
    }
    return out;
}

std::vector<const model::Horse*>
findHorses(const repository::Catalog& cat, const std::string& query,
           int rarityId) {
    std::vector<const model::Horse*> out;
    for (const auto& horse : cat.horses) {
        if (rarityId != 0 && horse.rarityId != rarityId) continue;
        if (contains_ci(horse.name, query) ||
            contains_ci(horse.description, query))
            out.push_back(&horse);
    }
    return out;
}

std::vector<const model::Stone*>
findStones(const repository::Catalog& cat, const std::string& query) {
    std::vector<const model::Stone*> out;
    for (const auto& stone : cat.stones)
        if (contains_ci(stone.name, query) ||
            contains_ci(stone.description, query))
            out.push_back(&stone);
    return out;
}

std::vector<const model::Potion*>
findPotions(const repository::Catalog& cat, const std::string& query) {
    std::vector<const model::Potion*> out;
    for (const auto& potion : cat.potions)
        if (contains_ci(potion.name, query) ||
            contains_ci(potion.description, query))
            out.push_back(&potion);
    return out;
}

std::size_t GlobalSearch::total() const {
    return items.size() + skills.size() + spells.size() + creatures.size() +
           fractions.size() + horses.size() + stones.size() + potions.size() +
           artifacts.size();
}

GlobalSearch searchAll(const repository::Catalog& cat,
                       const std::string& query) {
    GlobalSearch out;
    out.items = findItems(cat, query);
    out.skills = findSkills(cat, query);
    out.spells = findSpells(cat, query);
    out.creatures = findCreatures(cat, query);
    out.fractions = findFractions(cat, query);
    out.horses = findHorses(cat, query);
    out.stones = findStones(cat, query);
    out.potions = findPotions(cat, query);
    out.artifacts = findArtifacts(cat, query);
    return out;
}

}  // namespace game