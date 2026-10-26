#pragma once

#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"
#include "instances/CharacterSheet.hpp"

#include <optional>
#include <string>
#include <vector>

namespace game {

// Итог проверки/надевания предмета (по образцу TrainingCheck).
enum class EquipStatus {
    Ok,               // предмет надет; restricted=true — «не с полной
                      // эффективностью» (правило Древнего мастерства)
    UnknownItem,      // экземпляра нет в инвентаре листа
    NotEquipment,     // шаблон не помечен как экипировка (нет типа)
    NoSlot,           // у типа нет слота (Other) — надеть нельзя
    UnknownSlot,      // тип есть, одноимённого слота нет — сейчас ветка
                      // не возвращается, неизвестные случаи попадают в NoSlot
    ForbiddenRarity,  // Псевдонор: редкость выше доступной по Древнему
                      // мастерству (носить в инвентаре можно, надеть нет)
    ForbiddenSkill,   // Псевдонор: не выучены обязательные навыки предмета
                      // («Владение оружием N», «Абсолютное плутовское
                      // оружие», «Физическая сила N»); список недостающего
                      // — в missingSkills
};

struct EquipResult {
    EquipStatus status = EquipStatus::UnknownItem;
    int slotId = 0;                         // слот, куда встаёт предмет
    std::optional<int> replacedInstanceId;  // прежний предмет слота (замена)
    bool restricted = false;                // надет «не с полной эффективностью»
    // Минимальный уровень Древнего мастерства для редкости предмета
    // (заполняется только при ForbiddenRarity — для сообщения бота).
    std::optional<int> requiredMastery;
    // Недостающие обязательные навыки (заполняется при ForbiddenSkill).
    std::vector<std::string> missingSkills;

    bool allowed() const { return status == EquipStatus::Ok; }
};

// Экипировка: надевание/снятие предметов через CharacterDao. Носить
// неподходящий предмет в инвентаре разрешено, экипировать — нет
// (энциклопедия, Pseudonor/Skills.tex:6).
//
// Правила надевания предметов мира Псевдонор (Skills.tex:6, 21, 42,
// 87–91); предметы Атанора навыков не требуют:
//   * «Древнее мастерство N» — все предметы: редкость предмета
//     относительно лестницы навыка. Редкость «с ограничениями»
//     (на одну ступень выше полного доступа) надевается с флагом
//     restricted; итоговая эффективность — за гейммастером.
//   * «Владение оружием N» — дополнительно для типов «Оружие» и «Щит»,
//     по той же лестнице редкости, что у Древнего мастерства.
//   * «Абсолютное плутовское оружие» — дополнительно для плутовского
//     оружия (определяется по названию предмета: кинжалы, а также
//     «Ядовитый Посох», «Посох Крови», «Кастет Пустоши», «Хлыст
//     Могучего Океана» — яды, зельеварение и уличное оружие — сфера
//     Плута).
//   * «Физическая сила N» — для тяжёлого вооружения, как правило по
//     маркерам в названии предмета: «Огромный/Двуручный/Молот/Дубина»
//     → 2 («весьма тяжелые предметы»); «Меч (выкованный из металла
//     Ядра Планеты)» («невероятно сложен в использовании») → 3
//     («оружие любой тяжести»); «Щит (из метеоритного железа)»
//     («Тяжелый...») → 1 («тяжелые щиты и мечи»).
// Не выученный обязательный навык даёт статус ForbiddenSkill; при
// нескольких недостающих навыках (например тяжёлый кинжал «Абсолютного
// плутовского оружия» и «Физической силы» одновременно) возвращаются
// все недостающие — список missingSkills.
//
// Слот определяется по типу шаблона: equipment_type имеет одноимённый
// слот в equipment_slot, у типа Other слота нет.
class EquipmentService {
public:
    EquipmentService(repository::CharacterDao& dao,
                     const repository::Catalog& cat);

    // Проверка без изменения состояния.
    EquipResult checkEquip(const model::CharacterSheet& sheet,
                           int itemInstanceId) const;

    // Надевает предмет: слот берётся из типа шаблона, занятый слот
    // заменяется (прежний предмет снимается и остаётся в инвентаре).
    // Пишет character_equipment и обновляет лист.
    EquipResult equip(model::CharacterSheet& sheet, int itemInstanceId);

    // Снимает предмет из слота (предмет остаётся в инвентаре).
    // false — слот пуст.
    bool unequip(model::CharacterSheet& sheet, int equipmentSlotId);

    // Уровень навыка «Древнее мастерство» по навыкам листа: 0..5.
    int ancientMasteryLevel(const model::CharacterSheet& sheet) const;

private:
    repository::CharacterDao& dao_;
    const repository::Catalog& cat_;

    // id мира Псевдонор (по имени справочника; запасной вариант — 2).
    int pseudonorWorldId() const;

    // Максимальный уровень N выученных навыков вида «<prefix>N» (0..5).
    int skillLevelByPrefix(const model::CharacterSheet& sheet,
                           const std::string& prefix) const;
};

}  // namespace game
