#pragma once

#include "dao/Catalog.hpp"
#include "instances/CharacterSheet.hpp"
#include "templates/Skill.hpp"

#include <optional>
#include <string>

namespace game {

// Отношение ветки навыка к родному классу персонажа.
enum class ClassRelation { Native, Foreign, Hostile };

// Константы и производные правила классов/навыков из энциклопедии;
// используются CharacterService, TrainingService и клиентами (bot, demo).
// Числовые id классов совпадают с database/prepared_data/character_class.csv:
// 1 Воин, 2 Маг, 3 Технарь, 4 Плут.
class ClassRules {
public:
    static constexpr int kWarrior = 1;
    static constexpr int kMage = 2;
    static constexpr int kTech = 3;
    static constexpr int kRogue = 4;

    // Число начальных кругов первого уровня, доступных Магу при создании
    // (common.tex): «…получаете Магический навык первого уровня и
    // возможность изучить три круга магии первого уровня на выбор».
    static constexpr int kInitialCircles = 3;

    // Вражда семейств: Технарь <-> Воин, Плут <-> Маг.
    static ClassRelation relation(int nativeClassId, int skillClassId);

    // Пул очков прокачки ветки: у Мага 15, у остальных 10.
    static int pointPool(int skillClassId);

    // Стоимость навыка в очках прокачки: «Основной» — 1, прочие — 0.
    static int pointCost(int skillTypeId, int basicTypeId);

    // Сдвиг эффективной категории поверх родной (0 в родной ветке);
    // пары «чужой/враждебный»: базовый навык +1/+3,
    // талант (Фундаментальный) +2/+4, навыки Мага +1/+2.
    static int categoryShift(const model::Skill& skill, ClassRelation relation,
                             int fundamentalTypeId);

    // Мана за использование заклинания круга level: 1/3/6/10/15.
    static int spellManaCost(int level);

    // Имя навыка, требуемого заклинанием стихии уровня level:
    // в Атаноре — «N-ый круг магии <стихия>», в Псевдоноре —
    // «Познание <стихия> N». nullopt, если стихия неизвестна.
    static std::optional<std::string> spellRequirementName(
        bool athanor, int level, const std::string& elementName);

    // Уровень совершенствования (Pseudonor/Skills.tex): «изначально 0 и
    // повышается на единицу за каждый изученный основной навык». Считаем
    // по древним (Псевдонорским) навыкам типа «Основной», классовые
    // ограничений у них нет («Древнее мастерство»/«Древняя подготовка»
    // тоже в счёт). Вычисляемый показатель для любого персонажа (в БД
    // не хранится); атанорские навыки не повышают его.
    static int perfectionLevel(const model::CharacterSheet& sheet,
                               const repository::Catalog& cat);

    // Базовая категория сложности обучения древнего «Основного» навыка
    // (Pseudonor/Skills.tex, таблица «Цены»): «физическая сила»,
    // «эксперт по магии» и «мастер зельеварения» — I (1), прочие
    // веточные навыки — II (2). Навыки вне таблицы цен («Древнее
    // мастерство», «Древняя подготовка») — nullopt: платится только L.
    static std::optional<int> ancientBaseCategory(
        const std::string& skillName);

    // Ступень древнего навыка — число в конце имени («Познание Воды 2»
    // → 2; без номера, как у «Древней подготовки», — nullopt).
    static std::optional<int> ancientStep(const std::string& skillName);
};

// Круг магии: навык класса Мага типа «Основной» — «N-ый круг магии X»
// (Атанор) или «Познание X N» (Псевдонор, см. Pseudonor/Skills.tex).
bool isCircleSkill(const model::Skill& skill, const repository::Catalog& cat);

// Пересчитывает circleIds листа и флаг pendingCircleChoice.
void refreshCircles(model::CharacterSheet& sheet,
                    const repository::Catalog& cat);

// Кэш уровня = сумма потраченных очков по всем веткам (без записи в БД).
void refreshLevel(model::CharacterSheet& sheet);

}  // namespace game
