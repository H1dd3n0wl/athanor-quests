-- =====================================================================
-- V6__world_portals.sql
-- Порталы между измерениями (с 15 уровня) и привязка имущества к миру.
--
-- Персонаж, прошедший портал, меняет character.world_id, но имущество
-- остаётся там, где лежало: у вещей, надетых предметов, артефактов и
-- лошадей появляется world_id. Знания и сила (навыки, заклинания, мана,
-- очки прокачки) путешествуют вместе с персонажем; деньги раздельные
-- ещё с V3 (money_pp — Атанор, money_cc — Псевдонор, Легендариум).
--
-- Почему у экипировки свой world_id, а не «снимаем всё при переходе»:
-- в каждом мире персонаж может быть одет по-своему, и вернувшись он
-- находит прежний комплект на месте. Слот экипировки поэтому уникален в
-- пределах (персонаж, мир), а не персонажа целиком.
--
-- Предметы без владельца (склад/в пути) остаются без мира (world_id NULL).
--
-- Миграция повторяема (как V2..V5): ADD COLUMN IF NOT EXISTS, DO-блоки,
-- backfill по IS NULL.
-- =====================================================================

-- ------------------- Где лежит экземпляр предмета ---------------------
ALTER TABLE item_instance ADD COLUMN IF NOT EXISTS world_id
    INTEGER REFERENCES world (id);

-- Уже существующие предметы остаются в мире своего владельца.
UPDATE item_instance i
   SET world_id = c.world_id
  FROM character c
 WHERE c.id = i.owner_id AND i.world_id IS NULL;

-- ---------------------- Экипировка по мирам --------------------------
ALTER TABLE character_equipment ADD COLUMN IF NOT EXISTS world_id
    INTEGER REFERENCES world (id);

-- Мир надетого предмета — его собственный мир.
UPDATE character_equipment ce
   SET world_id = i.world_id
  FROM item_instance i
 WHERE i.id = ce.item_instance_id AND ce.world_id IS NULL;

-- Страховка для строк, чей предмет потерял мир: берём мир персонажа.
UPDATE character_equipment ce
   SET world_id = c.world_id
  FROM character c
 WHERE c.id = ce.character_id AND ce.world_id IS NULL;

ALTER TABLE character_equipment ALTER COLUMN world_id SET NOT NULL;

-- Слот уникален в пределах мира: старый PK (character_id,
-- equipment_slot_id) не давал надеть вещь того же слота после перехода
-- в другой мир.
DO $$
BEGIN
    IF EXISTS (SELECT 1 FROM pg_constraint c
                WHERE c.conrelid = 'character_equipment'::regclass
                  AND c.contype = 'p'
                  AND pg_get_constraintdef(c.oid) NOT LIKE '%world_id%') THEN
        ALTER TABLE character_equipment
            DROP CONSTRAINT character_equipment_pkey;
    END IF;
    IF NOT EXISTS (SELECT 1 FROM pg_constraint
                    WHERE conrelid = 'character_equipment'::regclass
                      AND contype = 'p') THEN
        ALTER TABLE character_equipment
            ADD CONSTRAINT character_equipment_pkey
            PRIMARY KEY (character_id, world_id, equipment_slot_id);
    END IF;
END
$$;

-- ---------------------- Артефакты по мирам ---------------------------
ALTER TABLE character_artifact ADD COLUMN IF NOT EXISTS world_id
    INTEGER REFERENCES world (id);

UPDATE character_artifact ca
   SET world_id = c.world_id
  FROM character c
 WHERE c.id = ca.character_id AND ca.world_id IS NULL;

ALTER TABLE character_artifact ALTER COLUMN world_id SET NOT NULL;

-- Надетый слот занимается в пределах мира: после перехода персонаж может
-- надеть в тот же слот артефакт другого мира. Перед созданием индекса
-- снимаем возможные дубли (правило «слот занят» раньше держал только код).
UPDATE character_artifact ca
   SET slot_id = NULL
 WHERE ca.slot_id IS NOT NULL
   AND EXISTS (SELECT 1 FROM character_artifact other
                WHERE other.character_id = ca.character_id
                  AND other.world_id = ca.world_id
                  AND other.slot_id = ca.slot_id
                  AND other.artifact_id < ca.artifact_id);

CREATE UNIQUE INDEX IF NOT EXISTS uq_char_artifact_world_slot
    ON character_artifact (character_id, world_id, slot_id)
    WHERE slot_id IS NOT NULL;

-- ------------------------ Лошади по мирам ----------------------------
ALTER TABLE character_horse ADD COLUMN IF NOT EXISTS world_id
    INTEGER REFERENCES world (id);

UPDATE character_horse ch
   SET world_id = c.world_id
  FROM character c
 WHERE c.id = ch.character_id AND ch.world_id IS NULL;

ALTER TABLE character_horse ALTER COLUMN world_id SET NOT NULL;

-- ------------------------------ Индексы ------------------------------
-- Лист персонажа собирается по «владелец + мир»; остальное — для
-- экрана «что осталось в другом мире».
CREATE INDEX IF NOT EXISTS idx_item_instance_owner_world
    ON item_instance (owner_id, world_id);
CREATE INDEX IF NOT EXISTS idx_char_artifact_world
    ON character_artifact (character_id, world_id);
CREATE INDEX IF NOT EXISTS idx_char_horse_world
    ON character_horse (character_id, world_id);
