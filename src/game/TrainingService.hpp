#pragma once

#include "SkillFamilies.hpp"
#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"
#include "instances/CharacterSheet.hpp"

#include <optional>
#include <string>
#include <vector>

namespace game {

// Итог проверки возможности обучения.
enum class TrainingStatus {
    Ok,                   // требования выполнены, средств/очков достаточно
    AlreadyKnown,         // навык/заклинание уже есть у персонажа
    Superseded,           // у персонажа есть высшая ступень того же семейства:
                          // низшая не изучается — высшая подразумевает её
    MissingPrerequisite,  // не выучены обязательные навыки-предпосылки
    NotEnoughMoney,       // цена выше баланса соответствующей валюты
    NotEnoughPoints,      // исчерпан пул очков прокачки ветки
    Unknown,              // записи нет в справочнике
};

// Кошелёк, которым оплачивается обучение.
enum class Currency {
    None,         // бесплатно
    Pp,           // рр — атанорский навык, изучаемый в Атаноре
    Cc,           // сс — атанорский навык, изучаемый в Псевдоноре (1 сс = 2 рр)
    Legendarium,  // L — псевдонорский (Древний) навык
};

// Результат проверки требований (состояние не меняется).
struct TrainingCheck {
    TrainingStatus status = TrainingStatus::Unknown;
    std::optional<int> cost;  // цена в валюте currency; нет — бесплатно
    Currency currency = Currency::None;  // кошелёк оплаты
    // Доплата Легендариумом: древние навыки, cost занимает сс.
    std::optional<int> legendariumCost;
    std::optional<int> pointCost;  // очки прокачки (Основной = 1)
    std::optional<int> effectiveCategory;  // категория для расчёта цены
    std::vector<int> missingSkillIds;  // невыученные предпосылки
    std::vector<std::string> customRequirements;  // текстовые требования
    // При статусе Superseded — перекрывающая (высшая) ступень семейства.
    int higherSkillId = 0;

    bool allowed() const { return status == TrainingStatus::Ok; }
    // Есть требования, которые нельзя проверить автоматически, — решение
    // остаётся за гейммастером.
    bool needsGmApproval() const { return !customRequirements.empty(); }
};

// Тренировка: проверка требований + списание цены и очков прокачки. Кубы и
// решения о ходе игры — за гейммастером; сервис фиксирует только факт
// обучения, стоимость и очки. Мутации листа идут через CharacterDao.
//
// Ступени навыков схлопываются: «Абсолютное кузнечное дело» подразумевает
// «Основы кузнечного дела» и остальные ступени того же семейства. Поэтому
// низшая ступень не продаётся, если высшая уже изучена (Superseded), а
// требование заклинания по кругу/Познанию удовлетворяет любая ступень не
// ниже требуемой. Индекс семейств строится один раз в конструкторе.
class TrainingService {
public:
    TrainingService(repository::CharacterDao& dao,
                    const repository::Catalog& cat);

    // Проверяет, можно ли выучить навык (состояние не меняется): цена по
    // training_price (эффективная категория = родная + сдвиг), очки прокачки
    // только за «Основной» с проверкой пула ветки.
    TrainingCheck checkSkill(const model::CharacterSheet& sheet,
                             int skillId) const;

    // Обучает навыку, если checkSkill().allowed(): списывает цену и очки,
    // пишет навык в БД и обновляет лист (уровень, круги). При отказе
    // состояние не меняется.
    TrainingCheck trainSkill(model::CharacterSheet& sheet, int skillId);

    // Заклинание требует выученных кругов магии (Атанор) / Познания стихии
    // (Псевдонор) по уровню и стихиям; собственной цены нет.
    TrainingCheck checkSpell(const model::CharacterSheet& sheet,
                             int spellId) const;
    TrainingCheck learnSpell(model::CharacterSheet& sheet, int spellId);

private:
    repository::CharacterDao& dao_;
    const repository::Catalog& cat_;
    const SkillFamilies families_;  // семейства-ступени, см. SkillFamilies

    // id мира, где ходовая валюта — рр (Атанор).
    int athanorWorldId() const;
    // id класса Маг / типа «Основной» / типа «Фундаментальный» (0, если нет).
    int mageClassId() const;
    int basicTypeId() const;
    int fundamentalTypeId() const;

    // Заполняет цены для навыка: атанорского — cost/currency/effectiveCategory
    // (рр или сс); древнего (Псевдонор) — цену обучения в сс (cost/currency)
    // и доплату Легендариумом (legendariumCost), по правилам «того же
    // самого» для всех классов и +2 категории во враждебной ветке.
    void fillPrice(const model::CharacterSheet& sheet, const model::Skill& skill,
                   TrainingCheck& check) const;
    // Цена из training_price по миру, группе, категории и ступени.
    const model::TrainingPrice* findPrice(int worldId, const std::string& group,
                                          int category, int step) const;

    // Баланс кошелька и его списание.
    int balanceFor(const model::CharacterSheet& sheet, Currency currency) const;
    void subBalance(model::CharacterSheet& sheet, Currency currency, int amount);

    // Потрачено очков в ветке класса.
    int branchSpent(const model::CharacterSheet& sheet, int classId) const;
};

}  // namespace game
