#pragma once

#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"
#include "instances/CharacterSheet.hpp"

#include <optional>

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
};

struct EquipResult {
    EquipStatus status = EquipStatus::UnknownItem;
    int slotId = 0;                         // слот, куда встаёт предмет
    std::optional<int> replacedInstanceId;  // прежний предмет слота (замена)
    bool restricted = false;                // надет «не с полной эффективностью»
    // Минимальный уровень Древнего мастерства для редкости предмета
    // (заполняется только при ForbiddenRarity — для сообщения бота).
    std::optional<int> requiredMastery;

    bool allowed() const { return status == EquipStatus::Ok; }
};

// Экипировка: надевание/снятие предметов через CharacterDao и гейтинг
// Псевдонорских предметов по редкости навыком «Древнее мастерство N»
// (энциклопедия, Pseudonor/Skills.tex). Носить неподходящий предмет в
// инвентаре разрешено, экипировать — нет; редкость «с ограничениями»
// надевается с флагом restricted (решение об эффективности за гейммастером).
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
};

}  // namespace game
