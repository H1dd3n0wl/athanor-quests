#include "SkillFamilies.hpp"

#include <algorithm>
#include <cctype>
#include <numeric>
#include <string>
#include <unordered_map>
#include <vector>

namespace game {

namespace {

// --- Разбор имени ступени -----------------------------------------------------

std::string lowered(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return text;
}

// Последнее слово имени: «Основы кузнечного дела» → «дела».
std::string lastWord(const std::string& name) {
    const std::size_t space = name.rfind(' ');
    return lowered(space == std::string::npos ? name : name.substr(space + 1));
}

// Совпадают ли хвосты имён по основе последнего слова. Нужно для первой
// ступени семейства: она стоит в родительном падеже («Основы кузнечного
// дела»), остальные — в именительном («Искусное кузнечное дело»), поэтому
// целые строки не сравниваются. Трёх символов достаточно, чтобы отличить
// «мечом» от «щитом», но пережить «дела»/«дело».
bool sameTail(const std::string& lower, const std::string& upper) {
    const std::string a = lastWord(lower);
    const std::string b = lastWord(upper);
    const std::size_t length =
        std::min<std::size_t>(3, std::min(a.size(), b.size()));
    return length > 0 && a.compare(0, length, b, 0, length) == 0;
}

// Число в конце имени: «Древнее мастерство 2» → («древнее мастерство», 2).
bool trailingNumber(const std::string& name, std::string* stem, int* number) {
    const std::size_t space = name.rfind(' ');
    if (space == std::string::npos || space + 1 >= name.size()) return false;
    const std::string tail = name.substr(space + 1);
    if (!std::all_of(tail.begin(), tail.end(), [](unsigned char c) {
            return std::isdigit(c) != 0;
        }))
        return false;
    *stem = lowered(name.substr(0, space));
    *number = std::stoi(tail);
    return true;
}

// Порядковое числительное в имени: «1-ый круг магии Огня», «2-ой
// магический навык». Возвращает основу без числительного и само число.
bool ordinalNumber(const std::string& name, std::string* stem, int* number) {
    for (std::size_t i = 0; i < name.size(); ++i) {
        const unsigned char c = name[i];
        // Числительное должно начинать слово: «2-ой», но не «12x».
        if (std::isdigit(c) == 0) continue;
        if (i > 0 && name[i - 1] != ' ') continue;
        std::size_t end = i;
        while (end < name.size() &&
               std::isdigit(static_cast<unsigned char>(name[end])))
            ++end;
        if (end >= name.size() || name[end] != '-') continue;
        // После дефиса — окончание порядкового числительного («ый», «ого»):
        // минимум один непробельный символ.
        std::size_t wordEnd = end + 1;
        while (wordEnd < name.size() && name[wordEnd] != ' ') ++wordEnd;
        if (wordEnd == end + 1) continue;
        *number = std::stoi(name.substr(i, end - i));
        *stem = lowered(name.substr(0, i)) + "#" +
                lowered(name.substr(wordEnd));
        return true;
    }
    return false;
}

// Ступень для сортировки внутри семейства: step из данных, иначе номер из
// имени. У навыков одного семейства шкала всегда одна и та же.
int ladderRank(const model::Skill& skill) {
    if (skill.step) return *skill.step;
    std::string stem;
    int number = 0;
    if (trailingNumber(skill.name, &stem, &number)) return number;
    if (ordinalNumber(skill.name, &stem, &number)) return number;
    return 0;
}

// Является ли ребро предпосылки «ступенчатым»: upper — следующая ступень
// той же линии, что и lower. Остальные рёбра DAG — веточные гейты
// («Развитое владение мечом» требует «Развитое воинство») и к семействам
// отношения не имеют.
bool ladderEdge(const model::Skill& lower, const model::Skill& upper) {
    // Ступени заданы в данных (атанорские лестницы, круги магии) и имена
    // сходятся по хвосту — страховка от числовых совпадений вроде
    // «2-ой круг магии Огня» ← «1-ый магический навык».
    if (lower.step && upper.step && *upper.step == *lower.step + 1 &&
        sameTail(lower.name, upper.name))
        return true;

    // Номер в конце имени (псевдонорские лестницы: step в данных пуст).
    std::string lowerStem;
    std::string upperStem;
    int lowerNumber = 0;
    int upperNumber = 0;
    if (trailingNumber(lower.name, &lowerStem, &lowerNumber) &&
        trailingNumber(upper.name, &upperStem, &upperNumber))
        return lowerStem == upperStem && upperNumber == lowerNumber + 1;

    // Порядковое числительное («1-ый магический навык» → «2-ой»).
    if (ordinalNumber(lower.name, &lowerStem, &lowerNumber) &&
        ordinalNumber(upper.name, &upperStem, &upperNumber))
        return lowerStem == upperStem && upperNumber == lowerNumber + 1;

    return false;
}

// --- Система непересекающихся множеств ----------------------------------------

class DisjointSet {
public:
    explicit DisjointSet(std::size_t size) : parent_(size), rank_(size, 0) {
        std::iota(parent_.begin(), parent_.end(), 0);
    }

    std::size_t find(std::size_t node) {
        while (parent_[node] != node) {
            parent_[node] = parent_[parent_[node]];
            node = parent_[node];
        }
        return node;
    }

    void unite(std::size_t a, std::size_t b) {
        a = find(a);
        b = find(b);
        if (a == b) return;
        if (rank_[a] < rank_[b]) std::swap(a, b);
        parent_[b] = a;
        if (rank_[a] == rank_[b]) ++rank_[a];
    }

private:
    std::vector<std::size_t> parent_;
    std::vector<int> rank_;
};

}  // namespace

SkillFamilies::SkillFamilies(const repository::Catalog& cat) {
    const std::size_t size = cat.skills.size();
    if (size == 0) return;

    std::unordered_map<int, std::size_t> position;
    position.reserve(size);
    for (std::size_t i = 0; i < size; ++i) position[cat.skills[i].id] = i;

    DisjointSet sets(size);
    for (std::size_t i = 0; i < size; ++i) {
        const model::Skill& upper = cat.skills[i];
        for (const int requiredId : upper.requiredSkillIds) {
            const auto it = position.find(requiredId);
            if (it == position.end()) continue;  // битая ссылка в данных
            if (ladderEdge(cat.skills[it->second], upper))
                sets.unite(i, it->second);
        }
    }

    std::unordered_map<std::size_t, std::vector<std::size_t>> groups;
    for (std::size_t i = 0; i < size; ++i) groups[sets.find(i)].push_back(i);

    for (auto& [root, members] : groups) {
        if (members.size() < 2) continue;  // одиночный навык — не семейство
        std::sort(members.begin(), members.end(),
                  [&cat](std::size_t a, std::size_t b) {
                      const int ra = ladderRank(cat.skills[a]);
                      const int rb = ladderRank(cat.skills[b]);
                      if (ra != rb) return ra < rb;
                      return cat.skills[a].id < cat.skills[b].id;
                  });
        SkillFamily family;
        family.skillIds.reserve(members.size());
        for (const std::size_t member : members)
            family.skillIds.push_back(cat.skills[member].id);

        const int index = static_cast<int>(families_.size());
        for (std::size_t stage = 0; stage < family.skillIds.size(); ++stage) {
            familyIdx_[family.skillIds[stage]] = index;
            stage_[family.skillIds[stage]] = static_cast<int>(stage) + 1;
        }
        families_.push_back(std::move(family));
    }
}

const SkillFamily* SkillFamilies::familyOf(int skillId) const {
    const auto it = familyIdx_.find(skillId);
    return it == familyIdx_.end() ? nullptr : &families_[it->second];
}

int SkillFamilies::stageOf(int skillId) const {
    const auto it = stage_.find(skillId);
    return it == stage_.end() ? 0 : it->second;
}

int SkillFamilies::sizeOf(int skillId) const {
    const SkillFamily* family = familyOf(skillId);
    return family ? static_cast<int>(family->skillIds.size()) : 0;
}

int SkillFamilies::topKnownId(const model::CharacterSheet& sheet,
                              int skillId) const {
    const SkillFamily* family = familyOf(skillId);
    if (!family) return sheet.hasSkill(skillId) ? skillId : 0;
    for (auto it = family->skillIds.rbegin(); it != family->skillIds.rend();
         ++it)
        if (sheet.hasSkill(*it)) return *it;
    return 0;
}

bool SkillFamilies::knowsAtLeast(const model::CharacterSheet& sheet,
                                 int skillId) const {
    const SkillFamily* family = familyOf(skillId);
    if (!family) return sheet.hasSkill(skillId);
    const int required = stageOf(skillId);
    for (const int member : family->skillIds)
        if (stageOf(member) >= required && sheet.hasSkill(member)) return true;
    return false;
}

bool SkillFamilies::hasHigherKnown(const model::CharacterSheet& sheet,
                                   int skillId, int* higherSkillId) const {
    const SkillFamily* family = familyOf(skillId);
    if (!family) return false;
    const int current = stageOf(skillId);
    for (const int member : family->skillIds) {
        if (stageOf(member) <= current) continue;
        if (!sheet.hasSkill(member)) continue;
        // Сообщаем высшую изученную ступень: именно она перекрывает низшую.
        if (higherSkillId) *higherSkillId = topKnownId(sheet, skillId);
        return true;
    }
    return false;
}

std::vector<int> SkillFamilies::collapse(
    const model::CharacterSheet& sheet) const {
    std::vector<int> collapsed;
    std::vector<bool> familySeen(families_.size(), false);
    for (const int skillId : sheet.skillIds) {
        const auto it = familyIdx_.find(skillId);
        if (it == familyIdx_.end()) {  // одиночный навык
            if (std::find(collapsed.begin(), collapsed.end(), skillId) ==
                collapsed.end())
                collapsed.push_back(skillId);
            continue;
        }
        if (familySeen[it->second]) continue;
        familySeen[it->second] = true;
        if (const int top = topKnownId(sheet, skillId)) collapsed.push_back(top);
    }
    return collapsed;
}

}  // namespace game
