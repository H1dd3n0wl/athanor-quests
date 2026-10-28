#pragma once

#include "dao/Catalog.hpp"
#include "instances/CharacterSheet.hpp"

#include <cstddef>
#include <unordered_map>
#include <vector>

namespace game {

// Семейство навыков-ступеней: цепочка, в которой каждая следующая ступень
// требует предыдущую себя. Примеры: «Основы кузнечного дела → Развитое
// кузнечное дело → Искусное → Абсолютное», «1-ый круг магии Огня → … →
// 5-ый», «Древнее мастерство 1..5», «1-ый магический навык → 2-ой».
// Ступени хранятся по возрастанию.
struct SkillFamily {
    std::vector<int> skillIds;
};

// Индекс семейств поверх справочника; строится один раз и дальше не меняется.
//
// Семейство определяется по структуре DAG предпосылок (skill_requirement), а
// не по имени: в справочнике есть одноимённые навыки, а имена ступеней
// склоняются («Основы кузнечного дела» против «Развитое кузнечное дело»),
// поэтому сравнивать строки целиком нельзя.
//
// Схлопывание ступеней — только представление: лист персонажа по-прежнему
// хранит все изученные навыки, а индекс отвечает, какую ступень показать и
// удовлетворяет ли высокая ступень требование низкой (обучение, заклинания).
class SkillFamilies {
public:
    explicit SkillFamilies(const repository::Catalog& cat);

    // Семейство навыка; nullptr — навык вне семейства (одиночный).
    const SkillFamily* familyOf(int skillId) const;
    // Номер ступени внутри семейства (1..N); 0 — навык вне семейства.
    int stageOf(int skillId) const;
    // Число ступеней в семействе; 0 — навык вне семейства.
    int sizeOf(int skillId) const;

    // Id высшей изученной ступени семейства; 0 — ничего не изучено.
    int topKnownId(const model::CharacterSheet& sheet, int skillId) const;
    // Изучена ли ступень не ниже данной (сама ступень или любая высшая).
    bool knowsAtLeast(const model::CharacterSheet& sheet, int skillId) const;
    // Изучена ли ступень выше данной; при true в higherSkillId — её id.
    bool hasHigherKnown(const model::CharacterSheet& sheet, int skillId,
                        int* higherSkillId) const;

    // Свёрнутый список навыков листа: по одному id на семейство (высшая
    // изученная ступень) плюс одиночные навыки. Порядок — как в листе.
    std::vector<int> collapse(const model::CharacterSheet& sheet) const;

    const std::vector<SkillFamily>& families() const { return families_; }
    std::size_t familyCount() const { return families_.size(); }

private:
    std::vector<SkillFamily> families_;
    std::unordered_map<int, int> familyIdx_;  // skillId -> индекс семейства
    std::unordered_map<int, int> stage_;      // skillId -> ступень (1..N)
};

}  // namespace game
