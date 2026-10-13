-- =====================================================================
-- V5__item_equipment.sql
-- Тип экипировки предмета.
--
-- item_template.equipment_type_id — FK на справочник equipment_type
-- (Helmet/Chest/Legs/Boots/Weapon/Shield/Other). NULL означает, что
-- предмет не является экипировкой (правила надевания — в
-- game/EquipmentService).
-- Слот надевания определяется по имени типа: equipment_slot содержит
-- одноимённые слоты, у типа Other слота нет — такой предмет надеть нельзя.
--
-- Миграция повторяема (как V2..V4): ADD COLUMN IF NOT EXISTS.
-- =====================================================================

ALTER TABLE item_template
    ADD COLUMN IF NOT EXISTS equipment_type_id INTEGER
        REFERENCES equipment_type (id);
