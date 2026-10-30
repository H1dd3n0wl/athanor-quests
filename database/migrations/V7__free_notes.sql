-- =====================================================================
-- V7__free_notes.sql
-- Произвольные строки инвентаря: текстовые записи игрока, не привязанные
-- к справочнику предметов (/give кладёт только шаблоны; штучные трофеи,
-- записки и прочее «что решил гейммастер» игрок дописывает текстом).
--
-- Записи привязаны к миру (как item_instance, V6__world_portals.sql):
-- инвентарь текущего мира выглядит одинаково и для справочных вещей,
-- и для текстовых заметок. Удаляются вместе с персонажем (CASCADE).
--
-- Миграция повторяема: CREATE TABLE IF NOT EXISTS.
-- =====================================================================

CREATE TABLE IF NOT EXISTS character_free_item (
    id           BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    character_id INTEGER NOT NULL REFERENCES character (id) ON DELETE CASCADE,
    world_id     INTEGER NOT NULL REFERENCES world (id),
    note         TEXT NOT NULL,
    created_at   TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE INDEX IF NOT EXISTS idx_char_free_item_char
    ON character_free_item (character_id, world_id);
